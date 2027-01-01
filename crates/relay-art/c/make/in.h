// What the files of c/make share.
#pragma once
#include "cloth/told.h"
#include "make/all.h"
#include "make/make.h"
#include "room/room.h"
#include "trod/trod.h"
#include "solid/hull.h"
#include "edit/edit.h"
#include "paint/bake.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <pthread.h>

#define NEW(m, T, ...) ({ size_t cap_ = 0; T *new_ = mem_grow(m, NULL, &cap_, 1, sizeof(T)); *new_ = (T)__VA_ARGS__; new_; })
MakeTool *make_tool(void *star);         // whose run it is
const char *make_word(Mem *m, Text t);                           // the same with a 0 behind it
const char *make_say(Mem *m, const char *how, ...) __attribute__((format(printf, 2, 3)));

// ---- room.c: how much memory there is, and turns at what takes much of it
enum { MAKE_AT_ONCE = 64 };
typedef struct { pthread_mutex_t lock; pthread_cond_t free; struct { const void *who; size_t bytes; } at[MAKE_AT_ONCE]; } MakeTurns;
/// How many things that take `each` bytes while they are made may be made at once, no more than there are threads. Those that are over help within them.
unsigned make_at_once(unsigned threads, size_t each);
/// How many processes the kernel has stopped for lack of memory (`oom_kill` in memory.events): in the group this runs in, and in the widest one round it
/// that can be read. `is`: there is such a count. `most`: what the group it runs in may have, in bytes; 0 where nothing says so.
typedef struct { bool is; uint64_t own, above, most; } MakeKilled;
MakeKilled make_killed(void);
/// What is known of a SIGTERM, and no more: the kernel stops one process, and systemd then ends the whole job with that signal.
const char *make_ended_by(Mem *m, MakeKilled was, MakeKilled now);
size_t make_left(void);                  // bytes this program may still take; SIZE_MAX where nothing says so
void make_turns(MakeTurns *t);
void make_turns_done(MakeTurns *t);
void make_turn(MakeTurns *t, const void *who, size_t bytes, size_t (*left)(void), double most_);
void make_turn_over(MakeTurns *t, const void *who, size_t bytes);

struct MakeNeeds;
/// A shape a recipe asked about while it ran, kept till others were asked about since: on() is asked ten times a strap, of one body. `run`: whose (CallStore's id), 0: free.
typedef struct { uint64_t run, used; RShape of; Mem mem; Bvh tree; Box3 box; bool any; } MakeAsked;
enum { MAKE_ASKED = 4 };
struct MakeTool {
    Mem mem;
    unsigned threads;
    Shelf shelf;
    SheetKept *kept;
    Hollows *hollows;
    GrainShelf tiles;
    StuffKit kit;
    Stuffs stuffs;
    Flatwork flat;
    Fonts fonts;
    MakeTurns turns;
    pthread_mutex_t asked_lock;
    MakeAsked asked[MAKE_ASKED];
    uint64_t asks;
    WorldKept grown;                     // the lands and castles asked for last, whose parts are asked for one by one
    void *levels;                        // the last levels (level/made.h)
    // Shown each asset as it is finished, before its files are written; NULL for nobody. By several threads at once, one asset each; the mesh
    // is there only for the call. With it nothing is taken from the shelf, as only files lie there.
    void (*seen)(void *of, const Mesh *finished, const RAssetRecipe *a);
    void *seen_of;
    bool alone;                          // a piece of a broken one is wanted by itself: its pictures go in its own file
    // What an asset of that name may have by the art.toml of the worktree `root`; NULL: 120,000 triangles, and open as it likes.
    void (*limits)(const char *root, const char *asset, uint64_t *budget, bool *closed);
    CallHelp help;                       // what a run of a recipe holds on to: `bounds` finds the tool by it
    // Makes what stands for others far away (far/far.h): its mesh, laid out and painted, its materials, and how bright they glow. NULL: nobody here can.
    const char *(*stand)(struct MakeNeeds *n, Mem *m, const RAssetRecipe *a, Mesh *mesh, Words *mats, Maps *maps, RStuffs *worn);
};

void make_asked_done(MakeTool *t, uint64_t run);      // what that run asked about is let go; 0: of all

// ---- walk.c: a recipe's shape as c/solid and c/model know it
Shape make_shape(Mem *m, const RShape *s, const StuffKit *kit);

// ---- needs.c: what those ask of the parts above them
/// A model that was read, by the name a recipe has for it.
typedef struct { Text path; RecipeKey key; Mesh mesh; const char *const *mats; size_t n; Bytes bytes; const char *name; bool plain; Words told; } MakeRead;       // name: the file's own, for a body in it; told: what was wrong as it fell, of cloth
LIST(MakeRead, MakeReads);
struct MakeCrafts; struct FigCloths; struct MakeCloth;
typedef struct MakeNeeds { MakeTool *tool; const CallStore *said; Mem mem; struct MakeCrafts *crafts; struct MakeCloth *cloth; ModelNeeds model; struct SculptNeeds sculpt; MakeReads files; Makers by; StuffKit kit; Stuffs stuffs; SheetTexels *texels; bool (*waits)(void *of); void *waits_of; } MakeNeeds;   // said: all of the recipe, once make_cloths had it; kit: the tool's, and what this recipe's files are
/// `n` stays where it is as long as anything is made by it.
void make_needs(MakeNeeds *n, MakeTool *t, unsigned threads);
void make_needs_done(MakeNeeds *n);
/// From here on what is made by it ends, with SOLID_LEFT, once `waits(of)` is false. `n->by` hands on `n` itself, so its own `go_on` is not to be set from outside.
void make_needs_while(MakeNeeds *n, bool (*waits)(void *of), void *of);
WorldNeeds make_world(MakeNeeds *n, unsigned threads);           // what a world grown for it asks
/// Cloth, and bodies it falls on, for `said`'s assets and figures (figure.c); not before `n` has its files.
void make_cloths(MakeNeeds *n, const CallStore *said);
void make_cloths_done(MakeNeeds *n);
/// Of each cloth in the asset, once it is made. `out` lies in `m`, its words as long as `n`.
void make_cloths_said(MakeNeeds *n, Mem *m, const RAssetRecipe *a, ClothTolds *out);
/// What `texture(high=)` lays over a figure, one mesh of all of it (asset.c). `names`: the slots, those of `mats` first.
Why make_high(MakeTool *t, Mem *m, MakeNeeds *needs, const char *name, const RTexture *tex, const Words *mats, double sharp, Mesh *out, Words *names, RSpan *at);
/// A hat, made to the head of the body it is for.
/// What makes shapes, for one that is asked for now: by this thread alone where others wait for it.
Makers make_by(const MakeNeeds *n);
Why make_hat(MakeNeeds *n, Mem *m, const RHat *h, unsigned threads, Mesh *out);
/// One more file; false with what is wrong where another of that name is another.
bool make_put(Mem *m, MakeFiles *out, const MakeFile *f, MakeWrong *wrong);
Why make_cloth(MakeNeeds *n, Mem *m, const Shape *s, Mesh *out);

/// What was taken out of something ready (c/open).
Why make_opened(MakeNeeds *n, Mem *m, const ROp *o, const Makers *by, Mesh *out);
/// The boxes a mesh's pieces lie in, the largest first.
void make_shells(Mem *m, const Mesh *of, V3s *lo, V3s *hi);

/// Finishing's marks taken off what is painted; but combed hair keeps its second colour's (asset.c).
void make_untinted(Mem *m, Mesh *mesh, const Words *mats, const RStuffs *worn);

// ---- clayed.c
/// The frames of a close look as the clay `s` is lies in them; `of` NULL: it is no clay.
SolidClose make_aimed(Mem *m, const RShape *s, const Xf *lies, const SolidClose *by);
Why make_clay(MakeNeeds *n, Mem *m, const RClay *c, const Makers *by, Mesh *out);
/// Edited by faces, edges and points (edited.c, c/edit): the mesh, and before it is closed, with the names its steps gave.
Why make_edit(MakeNeeds *n, Mem *m, const REdit *o, const Makers *by, Mesh *out);
Why make_edited(MakeNeeds *n, Mem *m, const RShape *s, const Makers *by, EditMesh *out);
EditChoice make_choice(Mem *m, const REditChoice *c);
Why make_form(MakeNeeds *n, Mem *m, const RForm *f, const Makers *by, Mesh *out);

// ---- tile.c
/// A tile painted, or a sheet of marks drawn: `own` goes when it is done. `most_`: no larger than that, 0 for its own size. False: it was stopped.
bool make_tile(MakeTool *t, Mem *m, Mem *own, const RTile *x, const char *name, uint32_t most_, Maps *out);

// ---- files.c: the models a recipe reads, from under `root` alone
bool make_read(Mem *m, const char *root, const char *path, Bytes *out, const char **why);      // one file, its bytes
Why make_files(MakeTool *t, Mem *m, const char *root, const RTextSpans *files, MakeReads *out, RSpan *at);

// ---- own.c: dense models of the maker's own, which `solid.file()` names
/// Once a recipe's files are read: a model too fine for the game becomes one that is thinned, mended and baked as what is sculpted here is, with its
/// own look where nobody painted it. In `one`, or in all of `r`'s assets for NULL. Asked again it changes nothing.
Why make_own(MakeTool *t, Mem *m, const char *root, const RRecipe *r, RAssetRecipe *one, const MakeReads *read, RSpan *at);
/// What was wrong with such models as they came, each in a line.
void make_own_said(MakeNeeds *n, Mem *m, const RAssetRecipe *a, Words *out);

// ---- help.c: what the calls of a recipe, and the stuffs of a file, ask
Design gild_design(Mem *m, const RDesign *d);                    // stuff/gild.c, whose header knows nothing of either
extern const CallHelp make_help;
extern const StuffHelp make_stuffs;
extern const Fonts make_fonts;                                   // fonts.c
bool make_effect(Star *s, Text ask, Text name);                  // effect.c
void make_vehicles(Star *s);
void make_water(Star *s, const RWater *told, Text name, bool falls, RSpan span);
bool make_made(Star *s, RSpan *at, Text *why);
StuffGuess make_guess(void *of, Text name);                      // src/render/material.rs, `by_name`
float make_guess_soft(Text name);                               // how far light goes in it, metres: skin
bool make_guess_water(Text name);                               // whether the glass of that name bends light as water does

// ---- looked.c: another look than real (c/look)
typedef struct { Mesh mesh; Words mats; RStuffs worn; } MakeFar;
LIST(MakeFar, MakeFars);
/// `bare`: it without the line round it, which is what is broken. `maps` where `painted`, and the sparser versions wear the same.
typedef struct { Mesh mesh, bare; Words mats; RStuffs worn; Maps maps; bool painted; MakeFars far; } MakeLooked;
Why make_guised(Mem *m, const RAssetRecipe *a, const char *name, const Mesh *mesh, const Words *mats, const Maps *maps, const RStuffs *worn, unsigned threads, MakeLooked *out);
void make_guise_tile(Mem *m, const RTile *x, unsigned threads, Maps *io);      // a picture that repeats, just made

// ---- sheet.c: a.texture(..) as what paints has it
Sheet make_sheet(Mem *m, const RTexture *t, const StuffKit *kit);

// ---- glb.c
Bytes make_glb(Mem *m, const char *name, const Mesh *mesh, Words mats, const Meshes *collision, const Maps *maps, const RStuffs *worn, const RSockets *sockets, Why *why);

// ---- draft.c
/// An asset's form alone, for a look at it: its parts where they lie, sculpted skins no finer than their longest side over `look`; nothing thinned, laid out, painted or
/// checked, and nothing of it is kept. Triangles with corner "normal", face "part" and "mat", points' marks. `mats`: the names "mat" counts.
/// `close` (NULL: all of it): the frames of a close look, `of` not said; clays are fine there and cut off beyond.
Why make_draft(Mem *m, const RAssetRecipe *a, MakeNeeds *needs, uint32_t look, const SolidClose *close, Mesh *out, Words *mats, RSpan *at);

// ---- kept.c: whole assets on the shelf
ShelfKey make_key(Mem *m, const RAssetRecipe *a, const MakeReads *read);
bool make_had(Mem *m, const Shelf *s, const ShelfKey *key, MakeFiles *out);
void make_keep(Mem *m, Shelf *s, const ShelfKey *key, const MakeFiles *files);
/// How large a quick look paints what was not painted yet.
enum { MAKE_QUICK = 1024 };
/// Whether pictures so large are painted for a quick look just as they are (`Texture::small`); so is what has none.
bool make_as_painted(const RTexture *t, uint32_t px);
/// Whether it was laid out whole before, in whatever colours: a quick look then paints over the pictures there are, however large. And that it was.
bool make_sized(const Shelf *s, const RAssetRecipe *a, const MakeReads *read);
void make_sized_put(Shelf *s, const RAssetRecipe *a, const MakeReads *read);

/// One sculpted part as it was made, whole, and with `tris` triangles of it left: so that another colour asks for neither again. `key` is found
/// first; false for one that hangs on more than its own shape (a cloth, a body), which is always made.
bool make_fine_key(Mem *m, const RShape *s, const MakeReads *read, ShelfKey *key);
bool make_fine_had(Mem *m, const Shelf *s, const ShelfKey *key, Mesh *out);
void make_fine_keep(Shelf *s, const ShelfKey *key, const Mesh *of);

double make_now(void);                   // seconds since something (room.c)

// ---- staged.c
/// What an asset is laid out and painted as: a state that wears the whole one's pictures, by that one's name.
Text make_dressed_as(const RAssetRecipe *a);
/// The state `a` says it is, made of the `whole` one finished; `mats` gets what its breaks show.
Why make_staged(Mem *m, const RAssetRecipe *a, const Mesh *whole, Words *mats, unsigned threads, double *sharp, Mesh *out);

// ---- asset.c
/// Of what each triangle is as the recipe has it, before all of them became one painted material: the first part with that material. None where it can't be told.
Ids make_kinds(Mem *m, const RAssetRecipe *a, const Mesh *of);
/// Whether nobody would take the thing for the same one (`solid_broken`): most of a stuff that is more than a little of it is gone. An export refuses that (check/check.c, "lod_lost").
bool make_lost_much(Mem *m, const RAssetRecipe *a, const Mesh *whole, const Mesh *far, unsigned threads);
/// One as it was built, for what hangs on a figure or is let go. All of `m`.
typedef struct { Mesh mesh; Words mats; V3 at; } MakePiece;
LIST(MakePiece, MakePieces);
typedef struct { Mesh mesh; Words mats; MakePieces pieces; bool painted; Maps maps; RStuffs worn; } MakeBuilt;
Why make_built(MakeTool *t, Mem *m, const RAssetRecipe *a, MakeNeeds *needs, MakeBuilt *out, RSpan *at);
Why make_asset(MakeTool *t, Mem *m, const RAssetRecipe *a, MakeNeeds *needs, MakeFiles *out, RSpan *at);
/// A mistake of the part at `at`; one that begins with "line 12: " or "line 12, bend(): " is of that line, and says which part it is for. False.
bool make_wrong(Mem *m, MakeWrong *w, RSpan at, const char *message);
