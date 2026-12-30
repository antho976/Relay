// What the files of c/since share.
#pragma once
#include "ask/look.h"
#include "mesh/bvh.h"
#include "review/measure.h"
#include "review/see.h"
#include "since/since.h"
#include "view/folder.h"
#include <float.h>

#define SAY(...) ask_say(m, __VA_ARGS__)

// ---- kept.c
/// A file of a version: `sum` of what was in it; `there`: it is in the version's folder (one that is too large, or was gone, is not).
typedef struct { const char *path, *sum; uint64_t size; bool there; } SinceFile;
LIST(SinceFile, SinceFiles);
/// `said`: it was looked at or named by the agent, and not only made.
typedef struct { uint64_t id; const char *label; bool said; SinceFiles files; } SinceVersion;
LIST(SinceVersion, SinceVersions);
/// The versions kept of a file, the oldest first. False: `why`.
bool since_versions(Mem *m, const char *root, const char *rel, SinceVersions *out, const char **why);
/// Keeps what is there now as the newest, and says so of it (`label` NULL: none). One that is kept already becomes the newest again.
bool since_keep(Mem *m, const char *root, const char *rel, const BodyNames *files, const char *label, bool said, SinceVersion *out, const char **why);
/// Where it can be made again, with today's art.toml. False: `why`.
bool since_lies(Mem *m, const char *root, const char *rel, const SinceVersion *v, const char **dir, const char **why);
/// Its files over those of today. `wrote`: which had another content.
bool since_restore(Mem *m, const char *root, const char *rel, const SinceVersion *v, BodyNames *wrote, const char **why);
/// By its number or its label, the newest of several; NULL.
const SinceVersion *since_named(Mem *m, const SinceVersions *l, const char *name);
const char *since_titled(Mem *m, const SinceVersion *v);        // "3", or "3 rough"
const char *since_listed(Mem *m, const SinceVersions *l, bool named);        // all of them, or those with a name, in a line
bool since_same(const SinceFiles *a, const SinceFiles *b);
const char *since_home(Mem *m, const char *rel);

// ---- form.c: one part beside the same one before
/// How a part got from where it was to where it is: turned about its middle, made larger, moved.
typedef struct { float turn[3][3], size; V3 from, to; float degrees; V3 axis; } SinceMove;
V3 since_moved(const SinceMove *x, V3 p);
V3 since_unmoved(const SinceMove *x, V3 p);
/// A part as it is compared. `form`: a sum of its triangles; `bend`: how much its surface bends in all, by its own size: what fine form there is, however many triangles say it.
typedef struct { const BodyPiece *is; Tri3s tris; float area, bend; V3 mid; Box3 box; uint64_t form; } SincePart;
LIST(SincePart, SinceParts);
typedef struct { uint32_t a, b; } SincePair;              // places in the two lists
LIST(SincePair, SincePairs);
SinceParts since_parts(Mem *m, const BodyOf *b, unsigned threads);
SincePairs since_paired(Mem *m, const SinceParts *a, const SinceParts *b);
/// `same`: form and place alike. Else what of it is a move, what a stretch along the axes, and what is neither: `most` metres at `at`, outwards or inwards (`out` below 0), on `share` of it;
/// `torn`: no move but a place that has nothing opposite, below 0 what was there and is gone, above 0 what is new there.
typedef struct { bool same, moved, sized; SinceMove move; float most, share, out; int torn; V3 at; } SinceForm;
/// The surface of a part, read at evenly spread places: linear colour as eyes have it (Oklab), roughness, metal, how far its relief leans.
typedef struct { V3 at; Rgba px; V3 lab; float rough, metal, lean; bool is; } SinceSpot;
LIST(SinceSpot, SinceSpots);
typedef struct { bool is; V3 lab[2]; float even[2], rough[2], metal[2], lean[2], apart, share; V3 at, was, now; } SinceLook;      // `apart`: place for place; `was`, `now`: the colours where that is most
SinceForm since_form(const SincePart *a, const SincePart *b, float least_, size_t spots, unsigned threads);
SinceLook since_skin(const BodyOf *x, const SincePart *a, const BodyOf *y, const SincePart *b, const SinceForm *f, size_t spots, float side, unsigned threads);

// ---- told.c
/// What there is to say of one change: `by` how much of what one sees it is, `of` the parts it is of (none: all of the thing), `says` the rest of the line.
typedef struct { float by; BodyNames of; const char *says; } SinceLine;
LIST(SinceLine, SinceLines);
/// One thing beside itself. `when`: the clip and the time at which most is another, where nothing is at rest.
typedef struct { SinceLines lines; const char *head; ReviewWhen when; bool any; } SinceTold;
SinceTold since_told(Mem *m, const BodyOf *a, const BodyOf *b, unsigned threads);
/// And what its recipe asks for that nobody sees: sockets, collision, versions for far away.
void since_asked(Mem *m, const RAssetRecipe *a, const RAssetRecipe *b, const Mesh *now, SinceTold *to);
const char *since_line(Mem *m, const SinceLine *l);
const char *since_place(Mem *m, const Mesh *s, V3 at);            // "[x, y, z] (top left)"

// ---- page.c
/// Both seen from where most is another. `seen`: the share of what is seen from all sides that is; `frame`: the place in the whole picture, in shares; `whole`: that is all of it.
/// `at`: that place on the body, of its part `part`, if it `is` one.
typedef struct { float seen; bool is; V3 at; const char *part; SeeCam cam, near; size_t size[2]; float frame[4]; bool whole; const BodyOf *of[2]; const Mesh *mesh[2]; } SinceSight;
SinceSight since_sight(Mem *m, const BodyOf *a, const Mesh *s, const BodyOf *b, const Mesh *t, unsigned threads);
/// The first large, the others small below it.
typedef struct { const char *name; SinceSight is; } SinceShown;
LIST(SinceShown, SinceShowns);
SeePaper since_page(Mem *m, const SinceShowns *l, const char *then, unsigned threads);
