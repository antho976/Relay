// Effects with a shape: an orb, a beam, lightning, a stream, a ring, a trail, an aura, a shield, a flame, an explosion; and what is no
// light but is lit: leaves, snow and rain in the wind, a splash and a ribbon of water. The C of src/fx. All go by one clock: the same
// second is the same picture, and after `round` seconds it is as it was. The same numbers on any number of threads.
//
//   FxAsk ask;  fx_read(star, json, name, &ask)           what one is asked for with (ask.c)
//   FxGlow g = fx_made(&mem, &now)                        what it is made of in one picture: lines, balls and mist of light
//   FxGlows *all = fx_glows(&mem, glows, n, ..)           all of them in a picture, as a ray finds them: fx_along, fx_share
//   fx_solid(&mem, &now, ..)                              what of it is a thing with faces
//   fx_written(&mem, &ask, ..)                            what it takes to a game: numbers and small pictures
//
// Not here: `Service::effect_named` and `effect_look` (look.rs), which are the service's, and what the graphics card is told.
#pragma once
#include "file/bytes.h"
#include "file/json.h"
#include "fluid/fluid.h"
#include "mesh/mesh.h"
#include "gpu/shine.h"
#include "render/flame.h"
#include "render/mood.h"
#include "star/star.h"

// ---- ask.c, flame.c: what is asked for
typedef enum { FX_ORB, FX_BEAM, FX_LIGHTNING, FX_STREAM, FX_RING, FX_TRAIL, FX_AURA, FX_SHIELD, FX_FLAME, FX_LEAVES, FX_PETALS, FX_FEATHERS, FX_ASH, FX_SNOW, FX_RAIN, FX_DUST,
    FX_SPLASH, FX_WATER, FX_EXPLOSION, FX_MUZZLE, FX_KINDS } FxKind;
extern const char *const fx_kinds[FX_KINDS];
bool fx_flies(FxKind k);         // what the wind carries, all through the picture
bool fx_small(FxKind k);         // of that what is made of flecks, and not of things with a face
/// What a flame of one make is like, in its own height.
typedef struct {
    const char *name;
    float size;                  // metres high when it is not said
    float base, slim;            // half as wide as this is what it stands on, and each tongue of it
    uint32_t tongues;
    float churn, blue;           // how much the air tears it; one that is not torn at all is worked out as it is
    float flicker, embers;       // how much its light goes up and down
    float sunk;                  // how much of its height is below the top of what it burns on: a wick stands in it, and it licks round a rag
    float casts;                 // how much more it lights than it is drawn: one that stands before a wall would else be drawn on white
    float gives;                 // how bright it is drawn, all through its middle: more, and it is no yellow any more but pale
} FxLike;
enum { FX_LIKES = 5 };
extern const FxLike fx_likes[FX_LIKES];
float fx_climbs(float size);                                              // seconds until what leaves the wick is at its tip
LIST(MoodSpot, MoodSpots);
typedef struct {
    Text name;
    uint32_t kind;
    bool has_at, has_to, has_draws;
    MoodSpot at, to, draws;          // `draws`: where an orb draws something up to itself from: the bowl under it
    MoodSpots path;                  // places it goes by, from the first to the last
    const char *on, *bursts;     // what it is on, of an aura; the asset that goes off, of an explosion; or NULL
    float size;
    V3 ramp[3];                  // of the core, of most of it, and of its edge and what is faint
    float wild, off;             // how wild it is, and how much comes off it: its mood
    float glow, light, speed;
    float round;                 // seconds until it is as it was
    uint32_t seed;
    float time, many, sparks, wisps;
    uint32_t rings;
    float twist, bend;
    bool strike, source;
    float rate;
    bool to_eye;                 // it faces the eye; else `facing`
    V3 facing;
    float runes;
    uint32_t points;
    float seconds, rise, cells;
    FxLike like;
    float wide, smoke;
    float coals;                 // whether a fire of wood lies on coals and chars what stands in it: not at 0
    float dust;                  // how much it blows off the ground, of an explosion
    V3 wind;                     // the air it is in, metres a second; `told` when it was said and is not the usual
    bool told, fiery;            // its colours are those of fire, whose foot is blue
} FxAsk;
LIST(FxAsk, FxAsks);
bool fx_faced(FxKind k);         // made of faces that are lit, and no light itself
/// What `effect("Name", "kind", ..)` holds, `name` empty for one said on the spot. False: what is wrong was told to `s`, which has its words.
/// Its texts point into `v`, or are the run's.
bool fx_read(Star *s, const Json *v, Text name, FxAsk *out);
enum { FX_MOST = 24 };           // effects in one picture
typedef struct { bool named; Text name; FxAsk ask; } FxSaid;              // by its name in the recipe, or as it is
LIST(FxSaid, FxSaids);
bool fx_read_all(Star *s, const Json *v, FxSaids *out);                    // `effects` of a render; `v`: NULL when not said
LIST(const char *, FxNames);
FxNames fx_names(Mem *mem, const FxAsk *a);                               // of all things it is put on
float fx_water_lasts(float size);                                         // how long a splash as wide as this takes, until its last drops are down
float fx_blast_lasts(float size);                                         // seconds until the last of an explosion is gone

// ---- where it is at one moment of a picture
typedef struct {
    V3s at;                      // its places: one, or two or more it goes by
    V3s *past;                   // the same some time before, `pasts` times, evenly from now back, of what leaves a trail
    size_t pasts;
    bool bare;                   // a flame with nothing it burns on: in a hand, in the air. Its foot is seen
} FxHere;
/// What a kind has to go by to be made for one picture.
typedef struct {
    const FxAsk *ask;
    float time, open;            // the second it is, of the picture's middle; how long the lens is open
    const FxHere *here;          // where it is at each of `moments`, an odd number
    size_t moments;
    V3s body;                    // points all over what it is on, half way through: of an aura
    const Eye *eye;
    uint32_t across;
    float exposure;              // what light is made larger by before it is shown: a glow of 1 looks the same in any light
    bool film;                   // shown as film shows it, which makes bright colours pale: what is to be orange has to be redder
    unsigned threads;
} FxNow;

// ---- noise.c
enum { FX_SLOPES = 256, FX_WRAP = 16 };
/// Noise that moves and comes round again: each corner of its lattice turns its own slope a whole number of times while a loop lasts. It
/// repeats in space too, every FX_WRAP cells.
typedef struct { uint32_t seed; V3 slopes[FX_SLOPES], points[FX_SLOPES]; } FxNoise;
/// Something worked out once for every way out from a middle, on a square folded round a ball, and read off after.
typedef struct { size_t n; Cell4s v; } FxSkin;

// ---- glow.c: light that hangs in the air by itself
/// A stroke of light, or a spark, which is one that may have no length: `c` is how bright its middle is to look at.
typedef struct {
    V3 at[2];
    float r[2];
    V3 c[2];
    bool dot;
    /// How much of what is behind it its middle hides. One that hides something is no light but a thing in it: its `c` is how much of the
    /// light there it gives back (`fx_lit`).
    float hides;
} FxLine;
LIST(FxLine, FxLines);
/// How a ray goes by a ball, measured from its middle in its own radius: where on it is nearest the middle, how near that is, and how far it
/// goes before something solid is in its way.
typedef struct { V3 o, d; float near, off, far; } FxPass;
typedef struct FxBall FxBall;
/// What a ray finds of a ball: light, and how much of what is behind it it hides. `of` is what the kind of ball goes by, `by` what all its
/// light is times.
typedef void (*FxPaint)(const void *of, const FxPass *p, float out[4]);
struct FxBall {
    V3 at, speed;                // how far it goes in a second
    float r, reach;              // how far out of it there is anything to see, in its radius
    V3s glows;                   // where in it its light comes from, when that is not all over it
    FxPaint paint;
    const void *of;
    float by;
    bool smoke;                  // smoke and dust show light and give none
};
LIST(FxBall, FxBalls);
/// Glowing mist: how hot each place of a box is, what heat looks like, and how bright a metre of it is at its hottest.
typedef struct { V3 lo; float step; size_t n[3]; Floats heat; V3 ramp[3]; float glow; } FxMist;
LIST(FxMist, FxMists);
typedef struct { V3 at, c; } FxGive;
LIST(FxGive, FxGives);

// ---- char.c: what a fire does to what stands in it and round it
typedef enum { FX_OTHER, FX_WOOD, FX_CLOTH, FX_METAL } FxStuff;
typedef struct {
    V3 foot;
    float round, high;           // how wide the fire is on its foot, half of it, and how high, in metres
    float block;                 // how large a block of char is
    uint32_t seed;
    float breath;                // how far through its loop it is times how often the embers in it breathe
    V3 ramp[3];
    float by;
} FxChar;
LIST(FxChar, FxChars);
typedef struct { V3 color; float rough, metal; V3 glow, n; float dull; } FxCharred;       // dull: what is left of its shine
/// What it makes of a place `at` that faces `n`; false where it does nothing. `whole`: only its colour on the whole matters.
bool fx_char_on(const FxChar *c, V3 at, V3 n, FxStuff of, V3 color, float rough, float metal, bool whole, FxCharred *out);
FxStuff fx_of_name(Text name);                                            // by what a material is called, for one that has no tiles
/// Of the fine tiles those of wood, of cloth and of metal, and those that are a coat on something: a bit for each by its number. Asked once.
void fx_tiles(uint64_t out[4]);
FxStuff fx_of_tile(const uint64_t tiles[4], uint8_t n);                   // by the number of the fine tile that lies there

/// One effect as it is in one picture: its lines at each of an odd number of moments.
LIST(FxLines, FxMoments);
typedef struct {
    FxMoments lines;
    FxBalls balls;
    FxMists mists;
    FxGives fires;               // places that light what is near and are seen by other means, as a cloud's fire is
    FxChars chars;
    float cast;                  // how much of what it gives falls on what is round it
    float white, soft;           // how much whiter that is than what is seen of it, and how near it grows no brighter any more
    float open;                  // seconds from its first moment to its last
} FxGlow;
FxGlow fx_made(Mem *mem, const FxNow *n);
V3 fx_heat(const V3 ramp[3], float h);                                    // what heat looks like
V3 fx_lights(const FxGlow *g);                                            // all it lights what is near with, every way

/// What of an effect is a surface: a mesh for each moment, the same faces in all, and what it is made of beside a white `color`.
LIST(Mesh, FxMeshes);
typedef struct {
    FxMeshes meshes;
    float rough, over, sheen;
    bool tint;                   // coloured by the layer "color" of its corners
    float glass, ior;            // of water: 1 and 1.33
    V3 absorb;                   // and what a metre of it takes of the light
} FxSolid;
/// At each of these times from the picture's middle. False: there is nothing of it.
bool fx_solid(Mem *mem, const FxNow *n, const float *offs, size_t many, FxSolid *out);

typedef struct FxGlows FxGlows;
/// How much of the light the air lets through, by how far it is; none asked when NULL.
typedef float (*FxDim)(void *of, float far);
/// How far off a ray's own way is for lines: from the middle of the lens, whatever part of it the ray came through.
typedef struct { V3 o, d; } FxPin;
typedef struct { const Flame **p; size_t n, cap; } FxFlames;
/// `across`: how many pixels wide the picture is. What they give is to be put among the lights as Fire, all to be aimed for, in the order
/// of `flames`; the first of them is light number `first`, and no more than `most` of them.
FxGlows *fx_glows(Mem *mem, const FxGlow *all, size_t n, const Eye *eye, uint32_t across, size_t first, size_t most, unsigned threads, FxFlames *flames);
bool fx_glows_none(const FxGlows *g);
bool fx_glows_move(const FxGlows *g);
size_t fx_glows_bytes(const FxGlows *g);
FxChars fx_glows_chars(const FxGlows *g);
/// Lights what is a thing and no light, each by what gets to it half way through the picture. `light` is asked from many threads.
void fx_lit(FxGlows *g, V3 (*light)(void *of, V3 p), void *of, unsigned threads);
/// All of them as the graphics card is told of them (gpu/gpu.h), lit or not yet. It looks into `g`, which has to stay. NULL: there is a ball
/// among them that no card knows.
GpuGlows *fx_told(Mem *mem, const FxGlows *g);
/// The light a ray finds on its way; `lets`: how much of what is behind gets through. `when` is its moment, 0 to 1.
V3 fx_along(const FxGlows *g, V3 o, V3 d, float far, float when, const FxPin *pin, FxDim dim, void *of, float *lets);
/// What a path that aimed for the lights where it came from counts of it: `odds` of each of the picture's lights there.
V3 fx_share(const FxGlows *g, V3 o, V3 d, float far, const float *odds, float pdf, FxDim dim, void *of);

// ---- for a game: films and maps, from flame.c, blast.c, flying.c, water.c and maps.c
/// How many pictures a side a flame's film has, and how many pixels wide each is; what one of them shows, in its height: how wide, how high,
/// and how much of that is below its place. `light` makes a byte of how much core, main colour, edge (0, 1, 2) and blue (3) a place has.
enum { FX_FLAME_SIDE = 8, FX_FLAME_WIDE = 256 };
void fx_flame_card(const FxLike *like, float wide, float out[3]);
typedef uint8_t (*FxLight)(void *of, size_t which, float much);
Bytes fx_flame_film(Mem *mem, const FxAsk *ask, const Eye *eye, FxLight light, void *of, unsigned threads);
/// An explosion's film: pictures of its cloud, the light that gets to it from each side, half as large, and how it goes, a quarter.
enum { FX_BLAST_SIDE = 8, FX_BLAST_WIDE = 512 };
void fx_blast_film(Mem *mem, const FxAsk *a, unsigned threads, Bytes out[3]);
void fx_blast_told(JsonOut *o, const FxAsk *a);
FxNames fx_blast_shards(Mem *mem, const char *of);                        // what is left of a thing that bursts, by name: its torn shell, its lid, and scraps of its side
FxAsk fx_blast_embers(const FxAsk *a);                                    // the small fires it leaves: as a game burns them, from a film of their own
float fx_blast_when(const FxAsk *a, float t);                             // the second of its loop at which it is so many of its own seconds old
/// What colour its smoke is at a step of the air: soot, or the fire beside it would make milk of it, and hardly greyer as it thins out.
V3 fx_blast_smoke(size_t at);
SmokeAsk fx_blast_cloud(const FxAsk *a, V3 under);                        // its cloud, for the picture's air. `under`: where it is when it is told no place
/// How open a lens is that nobody told, for what the wind carries: so that what is near it is soft, and what the picture is of is not.
float fx_lens(const FxAsk *a, const Eye *eye, uint32_t across);
Bytes fx_flying_shapes(Mem *mem, const FxAsk *a, size_t side);            // sixteen of them laid flat, four by four: their colours by the root, and how much of each pixel they cover
float fx_flying_many(const FxAsk *a);
void fx_flying_told(JsonOut *o, const FxAsk *a);
/// The crown and the jet of a splash from its start to its end, seen from a little above: the way its surface faces (right, up; half is
/// none), how much water there is behind a pixel, and how much of the pixel it covers.
enum { FX_WATER_SIDE = 8, FX_WATER_WIDE = 256 };
Bytes fx_water_film(Mem *mem, const FxAsk *a, unsigned threads);
void fx_water_told(JsonOut *o, const FxAsk *a);

// ---- look.c, seats.c, maps.c: what it takes to a game
/// How many particles there are at once, and how many times over a pixel of it is drawn on the whole.
void fx_cost(const FxAsk *a, float *particles, float *times_over);
/// The top of something, given its triangles' corners, and how far it reaches: `top` of src/render/draw.rs. False: there is none.
bool fx_top(const V3 *points, size_t n, V3 *top, float *reach);
/// What the recipe made: by name, with its materials as the recipe calls them and which of those each face is of.
typedef struct { Text name; const Mesh *mesh; const Text *mats; size_t mats_n; const uint32_t *slot; size_t slot_n; } FxThing;
typedef struct { V3 at[2]; } FxSeat;
LIST(FxSeat, FxSeats);
/// Places on what a fire is put on, from where it is put, and which way its skin faces there. None where it is not on one of `things`.
FxSeats fx_seats(Mem *mem, const FxAsk *a, const FxThing *things, size_t n);

/// Where what was made is kept, if it is: `what` says in words all that it hangs on, for whoever keeps to hash. Handed in, as cache.rs is.
typedef struct {
    void *of;
    bool (*had)(void *of, Text what, Mem *mem, Bytes *out);
    void (*put)(void *of, Text what, const void *bytes, size_t n);
} FxKeep;
typedef struct { const char *name, *what; Bytes png; } FxPicture;         // its file's name, ".png" and all, and what the material calls it
LIST(FxPicture, FxPictures);
/// What an effect takes to a game: the numbers, with the names of its pictures, onto `facts`, and those pictures. `keep`: NULL for none.
void fx_written(Mem *mem, const FxAsk *a, const FxKeep *keep, unsigned threads, JsonOut *facts, FxPictures *out);
