// All that a game's engine wants of a model beyond its look, for a .glb from anywhere: what it lacks, and the same model with that done. The maker's shape, UVs,
// materials and pictures stay as they are; what is new lies beside them.
//   hulls.c   what it is bumped into by: few convex pieces that lie close and leave its openings open; and the same looked at where a file has them
//   light.c   a second set of UVs, for baked light: whether there is one that will do, and one laid out
//   model.c   a file taken apart into one body in its own numbers, and written again
//   tidy.c    materials that are one, pictures that are one, empty or packed ill, names
//   told.c    what is wrong with all that, worst first, and what is done about it
// Metres, Z up, the front to -Y, as all else here has it, but where a file's own numbers are meant.
#pragma once
#include "mesh/mesh.h"
#include "file/bytes.h"
#include "tree/tree.h"

// ---- hulls.c
typedef struct { V3s at; Tris tris; } ReadyHull;                           // facing out
LIST(ReadyHull, ReadyHulls);
/// `most`: how many pieces at best; 0 for as many as its openings want, READY_PIECES at the most. `corners`: of each, 32 where it is 0. `near`: how far one may stand off the
/// model, metres; 0 for as suits its size.
typedef struct { size_t most, corners; double near; unsigned threads; } ReadyBump;
enum { READY_PIECES = 32 };
/// How hulls lie on a model. `out`: the most one of them stands off it, at `out_at`, and which of them; `bare`: the most of the model that stands out of all of them, at `bare_at`;
/// `shut`: litres of air further than `near` from the model that nothing gets into any more; `cell`: how fine it was looked at.
typedef struct { double near, out, bare, shut, cell; V3 out_at, bare_at; size_t out_of; } ReadyLies;
/// NULL, or why there are none.
const char *ready_hulls(Mem *m, V3s at, Tris tris, const ReadyBump *ask, ReadyHulls *out, ReadyLies *lies);
bool ready_hulls_lie(Mem *m, V3s at, Tris tris, const ReadyHulls *of, const ReadyBump *ask, ReadyLies *out);
/// Its points as an engine takes them, which makes a hull of whatever a file has there: false where they hold nothing.
bool ready_hull_of(Mem *m, V3s at, ReadyHull *out);

// ---- model.c
enum { READY_SETS = 6 };                                                    // of UVs, besides the one for light
typedef struct { const char *name; Mesh body; } ReadyFar;
LIST(ReadyFar, ReadyFars);
typedef struct { const char *name; V3s at; } ReadyOwn;                       // what a file has to be bumped into, by the name of its node
LIST(ReadyOwn, ReadyOwns);
/// A place with a name; `named`: it is a socket by its name already.
typedef struct { const char *name; Xf at; bool named; } ReadySpot;
LIST(ReadySpot, ReadySpots);
/// What lies in a file side by side, by the first of its nodes where they part.
typedef struct { const char *name; Box3 box; size_t tris; } ReadyThing;
LIST(ReadyThing, ReadyThings);
/// A file as one body where it stands: of triangles, each corner with "normal", "uv", "uv1" .., "tan" and "tan_w", "color" and "alpha" as far as the file has them, each face with its
/// "mat", the number of its material or READY_BARE.
#define READY_BARE UINT32_MAX
typedef struct {
    Tree *doc;                   // of the file, which may be changed
    const uint8_t *bin; size_t bin_n;
    const char *name;            // of the first mesh that is seen, or NULL
    Mesh body;
    ReadyFars far;               // its sparser versions
    ReadyOwns hulls;
    ReadySpots spots;
    ReadyThings things;
    size_t meshes, cameras, lights, bones, clips, shapes;
    bool moves;                  // it hangs on bones, has clips or shapes: it is not one body, and `body` is only where it stands at rest
    bool ours;                   // this tool wrote it
} ReadyModel;
/// NULL, or why it cannot be read. `file` has been said plainly (probe_plain) and stays as long as the model does. `only`: which of its things, SIZE_MAX for all of it as one.
const char *ready_read(Mem *m, const uint8_t *file, size_t n, size_t only, unsigned threads, ReadyModel *out);
void ready_moved(Mem *m, ReadyModel *t, const Xf *by);
/// A picture as it goes into a file.
typedef struct { const uint8_t *p; size_t n; const char *mime, *name; } ReadyPic;
LIST(ReadyPic, ReadyPics);
/// `hulls` are named after `name`; the document's images are `pics`, by their numbers. "light" of a corner goes in as the set of UVs behind the others.
const char *ready_written(Mem *m, const ReadyModel *t, const char *name, const ReadyHulls *hulls, const ReadySpots *sockets, const ReadyPics *pics, Bytes *out);

// ---- light.c
/// `twice`: the share of its pixels that two places have; `beside`: of those that touch another piece; `out`: whether it leaves the square; `side`: the least size of a picture, in
/// pixels, at which its pieces are a pixel apart, 0 for none.
typedef struct { bool there, out; double twice, beside; uint32_t side; size_t pieces; } ReadyLit;
ReadyLit ready_light_of(Mem *m, const Mesh *body, const char *set);
/// A "light" of its own; NULL or why not. `side`: how large a picture it is for.
const char *ready_light(Mem *m, Mesh *body, double density, unsigned threads, uint32_t *side, size_t *pieces);

// ---- told.c
typedef enum { READY_ANY, READY_HERO, READY_PROP, READY_BACKGROUND, READY_KINDS } ReadyKind;
typedef struct { const char *name; size_t tris, mats, hulls; uint32_t side, texel; double near; float light; } ReadyBudget;     // side: of a picture; texel: pixels a metre; light: of the light's picture
extern const ReadyBudget ready_BUDGETS[READY_KINDS];
/// What is wanted of it. Those with a -1 are done where they are missing, 0 not at all and 1 in any case.
typedef struct {
    const char *stem;            // of the file, for a name
    const char *name, *up, *front, *pivot;         // NULL: as it is, or as suits it
    bool pivot_said; V3 pivot_at;
    double height, size, scale;  // 0: not said
    ReadyKind kind;
    int collision, light, names, pictures, one;
    bool keep, write, screen;    // keep: what the file has to be bumped into, as it is; screen: its colours are as a screen has them, not as light
    size_t pieces, tris, only;   // 0: not said; only: which of its things, SIZE_MAX for all
    ReadySpots sockets;          // in the file's own metres
    unsigned threads;
} ReadyAsk;
/// `does`: what was done about it, NULL where that wants a word of whoever asks (`says` tells which). `worth`: the worst first.
typedef struct { const char *check, *says, *does; double worth; } ReadyFind;
LIST(ReadyFind, ReadyFinds);
LIST(const char *, ReadyWords);
typedef struct {
    ReadyFinds finds;
    ReadyWords facts;
    const char *name;
    bool ours, moves;
    size_t things;               // that stand apart from each other: a kit; else 0
    const char *of_things;
    uint32_t light_side; int light_set;             // -1: none
    Mesh body; ReadyHulls hulls; ReadyLies lies;    // for a picture of them
} ReadyTold;
/// All of it: what is wrong is told, and `out` is the file with that done. NULL, or why it could not be.
const char *ready_made(Mem *m, const uint8_t *file, size_t n, const ReadyAsk *ask, Bytes *out, ReadyTold *told);

// ---- tidy.c
typedef struct { size_t mats, pics, wide; double mb, px, texel; } ReadyWorn;          // of what is left: mb on the graphics card; px: pixels of its colours; texel: pixels a metre, the middle one
/// Materials and pictures as few as they can be without a change to be seen. `told` may get lines; `names`, `pictures`: what may be done.
const char *ready_tidy(Mem *m, ReadyModel *t, const ReadyAsk *ask, const char *name, ReadyPics *pics, ReadyWorn *worn, ReadyFinds *told);
const char *ready_name(Mem *m, const char *front, const char *stem);
bool ready_plain_name(const char *name);                                             // one that every program gives, and that says nothing
void ready_find(Mem *m, ReadyFinds *to, const char *check, double worth, const char *does, const char *how, ...) __attribute__((format(printf, 6, 7)));
