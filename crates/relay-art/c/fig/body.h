// A figure's body made from its recipe: src/rig/make.rs in C, and what src/engine.rs does with it until it is a figure with its clips. Bones, the
// skin grown or a body made whole, clothes cut from it, shoes and gloves, things put on it, their weights, and shapes for its face.
//
//   if (!fig_body(m, recipe, &needs, &figure, &at, &why)) ..     // `at`: where in the recipe what is wrong was said
//
// Cloth on it is garb.c's, and what it falls on fallen.c's.
#pragma once
#include "dress/hoard.h"
#include "recipe/recipe.h"
#include "fig/fig.h"
#include "rig/rig.h"
#include "rig/motion.h"

#include "fig/ask.h"
#include "fig/paint.h"
#include "fig/built.h"
#include "stuff/stuff.h"
#include "human/kept.h"
struct HeadLore; struct Hollows; struct HumanMore; struct WholeBody; struct FigCloths;
/// What is made elsewhere. `part`: a part's mesh with all the layers a part has (shapes::part_mesh): `index` its number, `slot` its material's and
/// `inner` that of what a cut made. `shape`: a shape alone, for what stands round a clip. `file`: a figure that was read, NULL for none.
/// `lore`: what every person's head is made from (skull_lore), asked for only where there is a person.
typedef struct {
    void *of; unsigned threads; NearAsk near;
    const struct HeadLore *(*lore)(void *of);
    bool (*part)(void *of, Mem *m, const RPart *p, const char *asset, uint32_t index, uint32_t slot, uint32_t inner, Mesh *out, const char **why);
    bool (*shape)(void *of, Mem *m, const RShape *s, Mesh *out, const char **why);
    const Figure *(*file)(void *of, Text path);
    struct Hollows *hollows;             // may be NULL
    const FigPaint *paint;               // may be NULL where nothing is painted
    const FigShop *shop;                 // may be NULL where nothing hangs or falls
    const StuffHelp *stuffs;
    uint8_t key[32];                     // of all the figure is made from
    struct FigCloths *cloths;
    StandKept *kept;                     // what the makes of one body have in common; may be NULL
    const struct FigAsk *ask;            // whose needs they are; NULL: nobody's, and nothing is kept
    Hoard *hoard;                        // its small pieces, for as long as it is being made (fig_made); may be NULL
} FigNeeds;
/// Said where what a figure needs was not handed in, as in a test of c/fig by itself. make/figure.c hands in all of it.
#define FIG_LATER "not in C yet: "

// ---- body.c
bool fig_body(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *out, RSpan *at, const char **why);
/// The same, or what an earlier run wrote down of it (FigAsk.shelf).
bool fig_body_once(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *out, RSpan *at, const char **why);
/// What hangs plumb from a belt, all of it there: put among what hangs on the figure (hang.c).
void fig_plumb(Mem *m, Figure *f, size_t joint, size_t up, V3 at, V3 side, V3s pts);
/// `ask`s way of making the bodies a figure is on: what it needs, before any of it is made. False with what a file is wrong in.
struct FigAsk;
bool fig_needs(Mem *m, const RFigureRecipe *r, const struct FigAsk *ask, FigNeeds *out, const char **why);
// ---- made.c: src/engine.rs, `figure_of`
/// A figure with its clips, its sparser versions and what its materials are of, as it goes into files.
typedef struct { Figure figure; Figure *lods; size_t many; RStuffs worn; FigMaps maps, *lent; Words unmade; unsigned alike; uint32_t px;     // clips left out, for none asked for them; alike: as FigAll has it
} FigMade;         // maps: the model's own, of its hair; lent: what a sparser one has, of what hangs on it; NULL: nothing
/// `want`: which clips.
bool fig_made(Mem *m, const RFigureRecipe *r, const FigNeeds *n, const FigWant *want, FigMade *out, RSpan *at, const char **why);

const LevelAsk *fig_levels(Mem *m, Clips clips);                            // the ground of each
/// Its lists of bones, chains and frames made its own: they may grow, and a sparser version shares them.
void fig_owned(Mem *m, Figure *f);
void fig_stuff(Mem *m, const RStuff *s, const StuffHelp *help, Json *is);   // a stuff put on a material
// ---- hang.c
/// Chains, ropes and what hangs on them, through every clip.
bool fig_hung(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, FigMade *made, RSpan *at, const char **why);
bool fig_fallen(Mem *m, const Figure *f, Clip *c, const RRagdoll *want, NearAsk near, const LevelAsk *level, unsigned threads, const char **why);      // c.ragdoll()
/// `physics.sim()`: assets let go and made a clip.
bool fig_let_go(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, FigMaps *maps, RSpan *at, const char **why);
// ---- skin.c
/// The same figure painted by its recipe's texture(): its mesh laid out, `maps` its pictures, `px` how large.
bool fig_painted(Mem *m, const RFigureRecipe *r, const FigNeeds *n, Figure *f, FigMaps *maps, uint32_t *px, RSpan *at, const char **why);
void fig_untinted(Mem *m, Mesh *mesh);

// ---- thin.c: a figure with less of it
bool fig_arms_alone(Mem *m, Figure *f, const char **why);                   // arms.c: all but its arms left out
Figure fig_with(Mem *m, const Figure *f, Flags keep);                       // only these faces, with the points they use (with_faces)
/// With about `tris` triangles, by how it goes in clips of the same bones. Points kept are points there were.
bool fig_fewer(Mem *m, const Figure *f, Clips clips, size_t tris, unsigned threads, Figure *out, const char **why);
/// The same, or what an earlier run made of the very same: of this skin on these bones, as it stands in the few moments of the clips it is thinned by.
bool fig_fewer_once(Mem *m, const FigNeeds *n, const Figure *f, Clips clips, size_t tris, Figure *out, const char **why);
Figure judge_turned(Mem *m, const Figure *f, float degrees, float scale);   // judge/taken.c: round Z, and made larger
void fig_raised(Mem *m, Figure *f);                                         // in its shoes it stands higher (fitted/mod.rs)
Mesh fig_lent(Mem *m, const Mesh *of);                                      // the same values in a list of layers of its own
/// build::join and finish::finish of what is put on a figure, `solid::fewer`, and UVs in metres.
Mesh fig_finished(Mem *m, const char *name, const Mesh *const *of, size_t n, double ao, double sharp, struct Hollows *kept, unsigned threads);
bool fig_thinned(Mem *m, const Mesh *of, size_t tris, Mesh *out, const char **why);
void fig_box_uv(Mem *m, Mesh *mesh);

// ---- people.c: what c/human, c/beast and c/graft make, asked in the recipe's words
/// Whole bodies; false with why. fluff: how much of a beast is its coat.
typedef struct { void *of; uint32_t (*slot)(void *of, const char *mat); } FigSlot;
struct FigPerson;
/// A body on the shelf. What is read may be anything: every place in it is one there is, or it is refused.
bool fig_human_keep(Mem *m, Bytes *to, const void *of);
bool fig_human_kept(Mem *m, Bytes from, void *out);                       // `out`: a Human
const char *fig_gait(const RFigureRecipe *r);                         // the way of going its beast has of its own (motion/four.c); NULL for none
bool fig_person(Mem *m, const RFigureRecipe *r, const Figure *f, const void *lumps, FigSlot slot, const FigNeeds *n, struct FigPerson **out, float *fluff, const char **why);
size_t fig_person_meshes(const struct FigPerson *p);
Mesh fig_person_mesh(const struct FigPerson *p, size_t i);
Hang fig_person_held(Mem *m, const struct FigPerson *p, V3 at);
void fig_person_finish(Mem *m, const struct FigPerson *p, Mesh *mesh, Ids part);
Morphs fig_person_morphs(Mem *m, const struct FigPerson *p, const Mesh *mesh, Ids part);
bool fig_moulded(const RHumanRecipe *h);
bool fig_eyes(Mem *m, Figure *f, const char *mat, const char **why);
bool fig_grafts(Mem *m, Figure *f, const RFigureRecipe *r, const FigNeeds *n, RSpan *at, const char **why);
const char *fig_word(Mem *m, Text t);                                       // the same with a 0 behind it
