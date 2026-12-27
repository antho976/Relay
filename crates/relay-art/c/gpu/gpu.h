// The same pictures drawn by the graphics card: src/render/gpu in C, with Vulkan itself (vk.h) in the place of wgpu. The card runs the very
// programs the Rust gives it (gpu/spirv/, made by tests/c_spirv.rs), on lists of the same bytes, so a picture is the same to the last bit.
// No window. What the card cannot do, or not now, is said in words, and whoever asked draws the picture by the processor (render/shoot.h).
//
//   GpuJob job = {.moments = .., .lights = .., .eye = &eye, .shot = &shot, ..};
//   GpuDone done;  Wrong why;
//   if (!gpu_film(&mem, &job, &done, &why)) ..      the processor's turn: `why.why` says what for
//
// Handed in: what lies behind the hooks a scene has (covers, water, fine tiles, fire, effects, hair, air) as plain lists: `Gpu..` below. The
// hooks themselves are of no use to a card. gpu/told.c makes them of what c/render and c/fx have; the tests make them of what the Rust has.
//
// vk.c is Vulkan, card.c the one card there is and what is kept on it, pipes.c its programs, store.c the lists that stay from picture to
// picture, load.c puts a picture's things there, air.c, glow.c, goes.c what hangs, shines and goes about in it, and shoot.c draws.
#pragma once
#include "render/mood.h"
#include "render/scene.h"
#include "render/shoot.h"
#include "render/sky.h"
#include "render/hair.h"

/// Who drew a picture, when it was the card.
#define GPU_CARD "graphics card"

// ---- what is laid on a surface
/// A tile and its smaller copies, each `side` points a side of eight bytes.
typedef struct { size_t levels; const size_t *side; const uint8_t *const *px; } GpuTile;
/// One stuff of a cover: numbers as the recipe has them (recipe.h, RCoat), its tile, and how open that lies on the whole.
typedef struct { GpuTile tile; bool high; double metres, up[2], height[2], share, patch, ragged, low, bed, path, mean[4], dry, far; float open; } GpuCoat;
typedef struct { uint32_t seed; bool along, is_wet; float wide; double bands, band, streaks, uneven, wear, dirt, wet, stain[3], rain; const GpuCoat *coats; size_t n; } GpuCover;
typedef struct { bool falls; GpuTile ripples, white; float ripple, foam, metres[2]; MaybeV3 murk; float per; } GpuWater;
/// How the fine tiles lie on a set (stuff/grain.h, GrainLaid).
typedef struct { size_t side; const uint8_t (*px)[4]; float metres, strength; } GpuGrain;
/// A fine tile, drawn: metres along its grain and across, and its picture, `side` points a side, with each half as large down to one.
typedef struct { float size[2]; size_t side, copies; const Rgba *const *px; } GpuFine;
/// How each hook of a material is opened: false where it is none of those known. All may be null, and then a material that has one is not
/// drawn by the card.
typedef struct {
    void *of;
    bool (*cover)(void *of, Mem *m, const Cover *c, GpuCover *out);
    bool (*water)(void *of, Mem *m, const Water *w, GpuWater *out);
    bool (*grain)(void *of, const GrainAt *g, GpuGrain *out);
    bool (*tile)(void *of, uint32_t number, GpuFine *out);                 // one of the library; false: there is none of that number
} GpuOpens;

// ---- what hangs in the air
/// A room for light, without it: how many places each way, where it begins, and how many of them a metre has.
typedef struct { size_t n[3]; V3 lo, per; } GpuPlaces;
/// `light`: which of the picture's lights its fire is, or SIZE_MAX, and `flame` that fire as numbers (flame.h).
typedef struct { const Puff *puff; const float *soft; size_t soft_n[3]; V3 lo, hi; float step; GpuPlaces eye, coarse; size_t light; const uint32_t *flame; size_t flames; } GpuCloud;
/// `rounds`: how many times over its light is thrown on; `stir`: the whirls its billows are of; `fine`: how fine it is worked out.
typedef struct { const Haze *haze; GpuPlaces places; const GpuCloud *clouds; size_t n; const Cell4 *stir; size_t stirs; float fine; size_t rounds; } GpuAir;
/// The air of a wide view: its numbers as far.wgsl reads them but for where its lists lie; and those: whirls, spray, and the skies of each
/// of its n[0] * n[1] columns. `shafts`: light falls into it in shafts.
typedef struct { size_t n[3]; uint32_t words[32]; bool shafts; const Cell4 *stir; size_t stirs; const float (*spray)[5]; size_t sprays; const V3 (*skies)[2]; } GpuFar;

// ---- light with a shape
typedef struct { V3 at[2]; float r[2]; V3 c[2]; bool dot; float hides; } GpuLine;
typedef struct { V3 lo, hi; uint32_t from, many; } GpuNode;
typedef struct { size_t n; const Cell4 *v; size_t many; } GpuSkin;
typedef struct { uint32_t seed; const V3 *slopes; size_t many; } GpuNoise;
typedef enum { GPU_ORB, GPU_SHIELD, GPU_FLAME, GPU_SMOKE, GPU_BED } GpuBallKind;
/// A ball and what it is painted with. `goes`: how far while the lens is open.
typedef struct {
    V3 at, goes;
    float r, reach;
    GpuBallKind kind;
    V3 ramp[3];
    float px, wild, rise, by, licks[2];
    uint32_t rims;
    GpuSkin skins[3];
    GpuNoise noises[2];
    bool celled;               // a shield's cells: the nearest three of each of `side` * `side` places, .. and each one
    size_t side, nears, cells;
    const uint32_t (*near)[3];
    const Cell4 *cell;
    // A flame or its smoke; `n` of none: it is worked out as it is.
    struct { V3 lo, hi, mid, blue; float round, much, r, much_blue; V3 axis[33]; float wide; size_t n[3]; const V3 *v; size_t many; } fire;
} GpuBall;
typedef struct { V3 lo; float step; size_t n[3]; const float *heat; size_t many; V3 ramp[3]; float glow; } GpuMist;
/// A box of it that is aimed for: which of the lights it is, that as numbers, and what burns in each place.
typedef struct { size_t light; const uint32_t *flame; size_t flames; V3 lo; float wide; size_t n[3]; const V3 *burns; size_t many; } GpuCast;
typedef struct { V3 foot; float round, high, block; uint32_t seed; float breath; V3 ramp[3]; float by; } GpuChar;
/// All effects of a picture. `lines`: `many` at each of `moments`; `nodes`, `order`: the tree over them; `tiles`: what the fine tiles are to
/// a fire, a bit each by number.
typedef struct {
    const GpuLine *lines; size_t many, moments;
    const GpuNode *nodes; size_t n_nodes;
    const uint32_t *order; size_t n_order;
    const GpuBall *balls; size_t n_balls;
    const GpuMist *mists; size_t n_mists;
    const GpuCast *casts; size_t n_casts;
    const GpuChar *chars; size_t n_chars;
    uint64_t tiles[4];
    V3 lo, hi;
} GpuGlows;

// ---- hair
/// `numbers`: hair.wgsl says which; `table`: how light spreads and is stained by so many hairs: on, back, far, far_wide.
typedef struct { float numbers[26]; const Cell4 *table; size_t many; } GpuHairKind;
/// `own`: three words a strand. `named`: strips of hair, each its kind, the last of `kinds`.
typedef struct {
    const HairPart *parts; size_t n;
    const uint32_t (*own)[3]; size_t strands;
    const GpuHairKind *kinds; size_t n_kinds;
    const Strips *named; size_t n_named;
    V3 lo; float cell; size_t cells[3];
    const HairCell *at; size_t n_at;
    const float *open; size_t n_open;
} GpuHair;

// ---- a picture
/// What a scene is made of (scene_new), and how it is looked at. What may be null is none there.
typedef struct {
    Moments moments;
    float least;
    const SceneTables *tables;
    const GpuOpens *opens;     // or null
    const GpuAir *air;         // or null
    const GpuHair *hair;       // or null
    const Plate *plate;        // or null: the sky as the eye has it
    const GpuFar *far;         // or null; with a plate only
    const GpuGlows *glows;     // or null
    const Light *lights; size_t n;
    const World *world;
    Catch catch_;
    const Eye *eye;
    const Shot *shot;
    bool pooled; V3 mid; float reach;                 // the subject's, for light that is kept and shared (pool.h)
    bool glow;                 // with what gives light by itself
    const Hangs *motes; size_t n_motes;
    bool relief; float span[2];
    uint64_t most;             // the most bytes it may take on the card; 0: a share of what is free
    double pieces;             // how large its first pieces are, of what they would be: 1, or less for a card others keep busy
    const Stop *stop;          // or null
    unsigned threads;
} GpuJob;
typedef struct { bool is; Mote mote; } GpuMote;
LIST(GpuMote, GpuMotes);
/// `moves`: something goes about while the picture is taken. `bytes`: held on the card for it. `motes`: of each asked about, none for one
/// that is hidden.
typedef struct { Film film; Notes notes; bool moves; uint64_t bytes; GpuMotes motes; RenderRelief relief; } GpuDone;

/// Draws it, one picture at a time however many threads ask. False: why not, and then nothing is lost but a moment.
bool gpu_film(Mem *m, const GpuJob *job, GpuDone *out, Wrong *w);
/// The card's name, or why there is none.
bool gpu_name(char out[256], Wrong *w);
/// Lets no more work to the card, waits for what it is at and lets go of it; how it was left. The first thing at the end of a program, which
/// does it by itself when it ends by `exit` or by main's return.
const char *gpu_rest(void);
/// Where programs as the driver made them are kept from one run to the next, which saves it seconds; null for nowhere, as it is at first.
void gpu_keep_in(const char *dir);
/// Another way to Vulkan than the system's library, for tests: a vkGetInstanceProcAddr; null for that one again. The card that was open is let go of.
void gpu_through(void (*start)(void));
