// An ask drawn: where the camera stands, what is lit by what, each picture of a sheet or a film, and what is said of them so that one need
// not be looked at to know whether it came out. The C of src/render/draw.rs, shaped.rs and around.rs, `Carried`.
//
//   DrawKit kit = {.star = s, .tables = &tables, .keep = &keep, .threads = 8};
//   if (!draw_ask(&m, &kit, given, n, fx, fxs, &ask, world, floor, &out, &why)) ..
//
// Handed in: what moves (`DrawBody`): the poses, bones and hair of a figure, which are rig's and groom's; a prop has none.
#pragma once
#include "ask/ask.h"
#include "ask/look.h"
#include "fluid/fluid.h"
#include "render/hair.h"
#include "render/rest.h"
#include "render/took.h"
#include "stuff/doc.h"

LIST(const char *, DrawNames);
typedef struct { const char *name; float length; bool round; } DrawClip;         // round: it goes round again
LIST(DrawClip, DrawClips);
/// A moment of a thing: which of its clips (-1: none), the second of it, and how far off that the lens is. How a clip goes round or stops at
/// its end is the body's.
typedef struct { int clip; float time, off; } DrawPose;
/// One groom, as far as a picture asks before its strands are made. `cm`, `wide`: how thick a lock and a hair of it are.
typedef struct { bool varied; float cm, wide; size_t roots; } DrawGroom;
/// Asked from many threads. Places are the figure's own, before it is put anywhere.
typedef struct {
    bool (*mesh)(const void *of, Mem *m, DrawPose at, Mesh *out);                                        // NULL: it only stands, and is none of c/shown's
    bool (*joint)(const void *of, Text name, uint32_t *which);                                           // whether it has that bone
    V3 (*bone)(const void *of, DrawPose at, uint32_t which);
    bool (*mount)(const void *of, DrawPose at, Text name, uint32_t which, V3 *out, Mem *m, const char **why);   // a place on it as a recipe says one: `head+0,.1,.12`
    uint32_t (*holds)(const void *of, uint32_t point);                                                  // which bone a point goes with
    void (*points)(const void *of, Mem *m, DrawPose at, const uint32_t *some, size_t n, V3 *out);
    Floats (*moments)(const void *of, Mem *m, int clip, uint32_t most);                                 // those of a clip that say the most
    size_t grooms;
    DrawGroom (*groom)(const void *of, size_t i);
    V3s (*guides)(const void *of, Mem *m, DrawPose at, size_t i);
    void (*strands)(const void *of, Mem *m, DrawPose at, size_t i, size_t fewer, Tress *out);           // `at` and `wide` as the figure has them
} DrawBody;
/// Something as it is drawn: triangles, a corner's `normal`, `uv` and `color`, a face's `mat`, and `named` and `part` where it has them.
typedef struct {
    const char *name;
    Mesh mesh;
    DrawNames mats, named, parts, joints;
    DrawClips clips;
    bool thing;                  // no skin, or hardly a bone
    bool poses;                  // it has a pose of its own where no clip is: hands that hold
    const void *of;
    const DrawBody *body;        // NULL: nothing of it moves by itself
    const void *stand;           // an AfarFacts (far/see.h): it stands for what is far away, and is a picture of that from wherever it is seen; or NULL
} DrawModel;

/// Where a clip has something carried, `t` seconds into the picture's.
typedef struct { const void *of; Xf (*place)(const void *of, float t); } DrawCarried;
/// Something to draw, read and made of what it is made of. `combed`: the same with its hair by the strand, for a picture near enough to
/// show one, or NULL. `put`: where a recipe puts it, before the ask's own place. `beside`: of a clip's scene: it is there, but the picture is not of it and
/// is not fitted to it. `many`: where it is many times; none: once.
typedef struct { const DrawModel *model, *combed; Materials mats; ThingAsk ask; Xf put; bool beside; DrawCarried carried; Twins many; } Given;
LIST(Given, Givens);

/// Asked in place of a picture: where all that would be in it is at each of its moments, one after the other, and what it is of (sheet2d/set.c).
typedef struct { void *of; void (*told)(void *of, const V3 *points, size_t n, size_t moments, const Given *given, size_t many); } DrawMeasure;
typedef struct {
    Star *star;                  // whose words for a name that is not there
    const SceneTables *tables;
    const PlumeKeep *keep;       // of smoke that was made before; or NULL
    unsigned threads;
    Stop stop;
    void *shelf;                 // the GrainShelf that fine tiles are of, for the graphics card; or NULL
    const DrawMeasure *measure;  // or NULL
    void (*over)(void *of, const Mesh *mesh);      // or NULL: told of each mesh once the last picture has taken it in, of what stands still, and of NULL when that holds for all
    void *of;
    const Eye *eye;              // or NULL: where the camera stands, whatever the ask says of it
} DrawKit;
LIST(Print, Prints);
typedef struct {
    Print print;
    bool has_glow, has_relief;
    Print glow;
    RenderRelief relief;
    Doc *sheet;                  // what the pictures of a sheet are and where, for a game to cut them out by; or NULL
    Prints film;                 // a film's pictures, when one was asked for; `print` is then its first
    Doc *report;
    Took took;
} DrawOut;
/// `world`: what the ask's own surroundings are, read, or NULL; `floor`: what a solid floor is made of, or NULL. `out->took` is closed by who asked.
bool draw_ask(Mem *m, const DrawKit *kit, const Given *given, size_t n, const FxAsk *fx, size_t fxs, const Ask *ask, const World *world, const Material *floor, DrawOut *out, const char **why);
double draw_round(float x, float by);
bool draw_clip(Mem *m, const DrawKit *kit, const Given *g, const Ask *ask, int *clip, const char **why);

// ---- for the files of c/ask that draw
/// One picture of a sheet: how the subject is turned and the time of its clips; degrees a second it is being turned by, and how many seconds
/// before or after its own time this is.
typedef struct { float turn; uint32_t frame; float time, rate, off; } DrawCell;
static inline DrawCell cell_at(const DrawCell *c, float off) { return (DrawCell){c->turn + c->rate * off, c->frame, c->time, c->rate, off}; }
static inline float cell_now(const DrawCell *c) { return c->time + c->off; }
/// Everything there is, with the clip each goes by.
typedef struct { const DrawKit *kit; const Given *given; const int *clips; size_t n; } DrawSet;
/// What of the picture effects go by when they are not told where to be.
typedef struct { V3 lo, hi; bool things; } DrawRound;
typedef struct { bool is; float r; } DrawReach;

bool draw_goes(const Given *g);
Xf draw_place(const Given *g, const DrawCell *c);
/// cut.c: all of it above `z` taken off, and what was solid there closed with a face of a colour.
Things draw_cut(Mem *m, const Things *all, float z, V3 color);
/// `own`: whether it was made for this moment; if not it is the model's.
Mesh draw_mesh(Mem *m, const Given *g, int clip, const DrawCell *c, bool *own);
Box3 draw_box(const V3 *p, size_t n);
bool draw_part(Mem *m, const DrawSet *all, Text name, size_t i, const DrawCell *c, V3s *out);
bool draw_part_any(Mem *m, const DrawSet *all, Text name, const DrawCell *c, V3s *out);
bool draw_ends(const DrawSet *all, Text name, size_t *which, uint32_t ends[2]);
void draw_points(const Given *g, int clip, const DrawCell *c, const uint32_t *some, size_t n, V3 *out);
bool draw_joint(const DrawModel *a, Text name);
bool draw_placed(Mem *m, const DrawSet *all, const MoodSpot *s, const DrawCell *c, V3 *at, DrawReach *r, const char **why);
bool draw_halo(Mem *m, const DrawSet *all, const HaloAsk *h, const DrawCell *c, float tall, V3 *at, float *r, const char **why);
bool draw_close(Mem *m, const DrawSet *all, const EyeAsk *view, float tall, const DrawCell *cells, size_t n, const V3s *points, V3s *out, const char **why);

// smoke.c: one smoke as it is in each picture, gone up round the things that stand in its way
bool draw_risen(Mem *m, const DrawSet *all, const SmokeAsk *s, const DrawCell *cells, size_t n, float r, float open, const Ask *ask, Clouds *out, bool *lost, const char **why);

// shaped.c: where a picture's effects are
FxAsks draw_rooted(Mem *m, const DrawSet *all, const FxAsk *fx, size_t n, const DrawCell *c);
/// Of each effect where it is at each moment of a picture whose lens is open so long: 3 of them, or 1.
bool draw_here(Mem *m, const DrawSet *all, const FxAsk *fx, size_t n, const DrawCell *c, const DrawRound *round, float open, FxHere **out, size_t *many, const char **why);
typedef struct { V3 foot; float tall, wide; } DrawFire;
LIST(DrawFire, DrawFires);
bool draw_fires(Mem *m, const DrawSet *all, const FxAsk *fx, size_t n, const DrawCell *c, const DrawRound *round, DrawFires *out, const char **why);
void draw_reach(Mem *m, const FxAsk *a, const FxHere *h, bool alone, V3s *out);
bool draw_in_view(const FxAsk *a, const FxHere *h, const Eye *eye);
LIST(FxSolid, FxSolids);
bool draw_solids(Mem *m, const DrawSet *all, const FxAsk *fx, size_t n, const DrawCell *c, const DrawRound *round, float open, size_t many, const Eye *eye, uint32_t across, unsigned threads, FxSolids *out, const char **why);
/// `whole`: the eye that sees all of the picture, and how wide that is. `lights`: those there are, to which its own are put. NULL out: it has none.
bool draw_glows(Mem *m, const DrawSet *all, const FxAsk *fx, size_t n, const DrawCell *c, const DrawRound *round, float open, const Eye *eye, uint32_t across, const Eye *whole, uint32_t whole_across, float exposure, bool film, unsigned threads, Lamps *lights, FxGlows **out, const char **why);
bool draw_lasts(const FxAsk *fx, size_t n, float *out);

// moments.c
/// The things of a picture as they are at each of some moments of its time, evenly from when the lens opens to when it shuts: of each thing
/// its meshes, one alone where only its place changes, and its places. `blur`: how far anything goes meanwhile, in pixels.
typedef struct { Mesh *meshes; size_t n; Xf *places; size_t many; float blur; } DrawMoved;
LIST(DrawMoved, DrawMoveds);
DrawMoveds draw_moments(Mem *m, const DrawSet *all, const DrawCell *c, float open, const Eye *eye, uint32_t across, size_t room, unsigned threads, float *blur, size_t *many);
/// A sheet of paper as a studio has it: flat under the subject, curving up behind it, too wide to see the end of.
Mesh draw_paper(Mem *m, float z, V3 mid, float r, V3 back, bool curve);

// said.c
/// What is measured of one picture. `area`: where the subject is, the last pixels in it; `cut`, `shade`: the sides (left, top, right, bottom)
/// it and its shadow are cut by; `alone`: it is effects and nothing else.
typedef struct { float samples; uint32_t top; float noise, worst; uint32_t worst_at[2]; bool done, late; float seen, all, blown, dark, bright, own; bool placed; uint32_t area[4]; bool cut[4], shade[4]; size_t bytes; bool alone, effect; const V3 *there; } DrawSaid;
LIST(DrawSaid, DrawSaids);
DrawSaid said_of(const Film *f, const Print *p, float exposure, size_t bytes, bool alone);
DrawSaid said_all(const DrawSaid *l, size_t n);
Doc *said_told(Mem *m, const DrawSaid *s, const Ask *ask);
