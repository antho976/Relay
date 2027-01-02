// What the files of c/onlook share.
#pragma once
#include "ask/draw.h"
#include "ask/look.h"
#include "hairs/hairs.h"
#include "mesh/bvh.h"
#include "onlook/onlook.h"
#include "probe/great.h"
#include "review/bones.h"
#include "review/cut.h"
#include "review/model.h"
#include "review/see.h"
#include "shown/shown.h"
#include "sight/in.h"

#define SAY(...) ask_say(m, __VA_ARGS__)

/// One file, read and unpacked. `part`, `parts`: its nodes by their names, of each triangle; of a file with one node its materials. `form`: without what one looks through, for
/// clay; its triangles are not `body`'s. `wrong`: what is wrong with it, once `judged`.
typedef struct {
    bool is, judged, noted;      // noted: c/since has it as a version
    double used;
    uint8_t key[32];
    Mem mem;
    const char *path;
    bool glass, glassy;          // it has glass, whose grain takes more rays to go; and it has much of it
    bool fbx;
    Bytes file;
    ShownFigure f;
    struct LookSeens seen;
    Materials lit, clay;         // `clay`: all of one grey, with its holes
    BodyOf body, form;
    V3 lo, hi;
    float big;
    Bvh tree;
    SightFacts facts;
    Faults wrong;
    bool combed;                 // `comb` is open: its real hairs, those beside the file whose key that is
    Mem comb;
    uint8_t comb_key[32];
    const DrawModel *hairs;      // with them and without the strips; NULL: it has none, or `bald` says why not
    const char *bald;
    DrawNames strips;            // whose materials they are drawn in place of
    ProbeGreats great;           // of those the few it cannot be looked at with, or that an engine will show (probe/great.c)
} OnlookModel;
enum { ONLOOK_MODELS = 2 };
struct OnlookKept { pthread_mutex_t lock; OnlookModel of[ONLOOK_MODELS]; bool ready; SceneTables tables; };

/// How long each step took, for who asks (`stages`).
typedef struct { const char *what; double secs; } OnlookLap;
LIST(OnlookLap, OnlookLaps);
typedef struct { Mem *m; const OnlookWith *with; OnlookKept *k; Star *star; const char *why; OnlookLaps laps; double since; } Onlook;
void onlook_lap(Onlook *o, const char *what);

// ---- keep.c
/// The file at a path under `root`, as it was kept if its bytes are the same. NULL: `o->why`.
OnlookModel *onlook_model(Onlook *o, const char *root, const char *path);
/// Its real hairs as they lie beside the file now, into `a->hairs`.
void onlook_hairs(Onlook *o, OnlookModel *a, const char *root, const char *path);
/// A place as the file has it, and back.
const char *onlook_place(Mem *m, const OnlookModel *a, V3 p);
/// Its great faults, into `a->great`.
void onlook_great(Onlook *o, OnlookModel *a);

// ---- stand.c
/// Where a picture is taken from: all a camera has to have to stand there again. `wide`, `high`: of the picture it was made for; `part`: which piece of that is shown.
typedef struct { V3 from, to; float roll, lens; uint32_t size[2]; float part[4]; } OnlookEye;
/// `blocked`: NULL, or in words what stands before the place that was asked for; `key`: what it was asked by; `kept`: it stood there before; `wide`, `high`: its picture, where that is no matter of the eye alone.
typedef struct { const char *name, *key; OnlookEye eye; bool near, kept; float across; V3 at; size_t wide, high; const char *blocked; } OnlookStand;
LIST(OnlookStand, OnlookStands);
SeeCam onlook_cam(const OnlookEye *e);
/// Which way a word or two angles look from. False: `o->why`.
bool onlook_way(Onlook *o, const Json *j, float way[2], const char **name);
OnlookStand onlook_whole(Onlook *o, const OnlookModel *a, const float way[2], const char *name, uint32_t side);
/// `n`: how many of `v` there are: a pixel (2), a place (3), with metres across (4), with a turn, a tilt and metres (6); 0: a `name`.
typedef struct { const char *name; float v[6]; size_t n; } OnlookNear;
LIST(OnlookNear, OnlookNears);
bool onlook_nears(Onlook *o, const Json *j, OnlookNears *out);
/// `way`: NULL, or the angles it is to be seen from; `eye`: NULL, or the one it was clicked in.
bool onlook_near(Onlook *o, const OnlookModel *a, const OnlookNear *n, float across, const float *way, const OnlookEye *eye, uint32_t side, OnlookStand *out);
bool onlook_hit(const OnlookModel *a, const OnlookEye *e, float x, float y, V3 *at, uint32_t *tri);
/// A place seen on a photograph: its pixel there, and where on the model it is.
typedef struct { double x, y; V3 at; } OnlookPin;
LIST(OnlookPin, OnlookPins);
/// The camera of a photograph, from places seen on it. `said`: how far off it is, and which point does not fit.
bool onlook_photo(Onlook *o, const OnlookPins *pins, const size_t size[2], OnlookEye *out, const char **said);
const char *onlook_part(const OnlookModel *a, uint32_t tri);

// ---- draw.c
typedef enum { ONLOOK_NEUTRAL, ONLOOK_DAY, ONLOOK_NIGHT, ONLOOK_LIGHTS } OnlookLight;
extern const char *const onlook_lights[ONLOOK_LIGHTS];
typedef enum { ONLOOK_LIT, ONLOOK_CLAY, ONLOOK_COLOR, ONLOOK_NORMALS, ONLOOK_TEXELS, ONLOOK_SHOWS } OnlookShow;
extern const char *const onlook_shows[ONLOOK_SHOWS];
/// `strips`: its strips, where it has real hairs too.
typedef struct { OnlookShow show; OnlookLight light; bool clean, near, strips; } OnlookHow;
/// `card`: the graphics card drew it; `square`: texels a square of the checker is wide.
typedef struct { bool traced, card; float samples; uint32_t square; } OnlookDrawn;
bool onlook_draw(Onlook *o, OnlookModel *a, const OnlookEye *e, const size_t size[2], OnlookHow how, SeePhoto *out, OnlookDrawn *said);
/// What a rough grey ball of 128 comes out as in each light, seen from 3/4: half of it is darker than the first, and the second is its lit side.
extern const uint8_t onlook_greys[ONLOOK_LIGHTS][2];

// ---- patch.c
/// What of a place as wide as a near picture can be measured and led to what strangers found worst more often than dice did (42 models, 91 faults: 2 Jan 2027). What did not, is not here: how
/// soft its picture is, how often one mark comes again, ragged outlines, open edges, ends in the air. What is left over goes to each stuff no place shows yet, the finest made first (the six arms: 9 of 12
/// faults of fingers, nails and cord in a place, 4 without).
typedef enum { PATCH_MEET, PATCH_LARGE, PATCH_MIDDLE, PATCH_COARSE, PATCH_NAMED, PATCH_TONE, PATCH_STUFF, PATCHES } OnlookKind;
/// `seen`: pixels of it from all sides; `most`, `share`: the two stuffs there is most of; `two`: those whose colours are nearest.
/// `stuff`: each that is in it, its share of the picture, and the pieces of it that stand apart there; `dull`: how much of it is flat and of one colour or the inside of an open end; `back`: seen from within.
typedef struct { uint32_t is, pieces; float share, apart; } OnlookStuff;
enum { STUFFS = 24 };
typedef struct { V3 at; OnlookEye eye; OnlookKind why; uint32_t seen, most[2], two[2], stuffs; float there, share[2], is[PATCHES], dull, back; OnlookStuff stuff[STUFFS]; } OnlookPatch;
LIST(OnlookPatch, OnlookPatches);
/// The eight places to look at near, `wide` metres each, from where a player stands (`from`).
OnlookPatches onlook_patches(Onlook *o, const OnlookModel *a, V3 from, float wide, uint32_t side);
const char *onlook_patch_said(Mem *m, const OnlookModel *a, const OnlookPatch *p, float wide);

// ---- sheets.c
/// Where a player stands: `seen`, when the whole is first seen; `near`, the nearest. Metres, 0 where nobody said.
typedef struct { float seen, near; } OnlookReach;
OnlookReach onlook_reach(const OnlookModel *a, OnlookReach said);
/// The whole as a stranger sees it, and `b`, how it was before (NULL: none), under it, by the same cameras.
SeePaper onlook_stranger(Onlook *o, const OnlookModel *a, const OnlookModel *b, OnlookReach r);
/// The places a player's eye is nearest to, each a picture with its letter; `said`: a line for each.
SeePaper onlook_closest(Onlook *o, const OnlookModel *a, OnlookReach r, Doc *said);
bool onlook_bare(const OnlookModel *a);          // it has no pictures yet
/// For somebody who has not made it, in colour: all of it from four sides and from between them, each near place's letter once where it lies; then four of those places a sheet.
enum { HAND_NEAR = 2, HANDS = 4 };
typedef struct { SeePaper of[HANDS]; } OnlookHand;
bool onlook_hand(Onlook *o, OnlookModel *a, OnlookReach r, OnlookHand *out);

// ---- glow.c
/// Of what glows so strongly that it is shown in another colour than it was given: which, what as, and how strong it may be. "" where all keeps its own.
const char *onlook_glows(Mem *m, const OnlookModel *a);
