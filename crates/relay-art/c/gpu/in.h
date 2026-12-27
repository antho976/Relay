// What the files of c/gpu have among themselves.
#pragma once
#include "gpu/gpu.h"
#include "base/sort.h"
#include "gpu/vk.h"

typedef struct { uint8_t b[32]; } GpuKey;
GpuKey gpu_key(const void *a, size_t an, const void *b, size_t bn);        // of these one after another
#define GPU_NONE UINT32_MAX

// ---- pipes.c: the programs
typedef enum { PIPE_PATHS, PIPE_SCOUTS, PIPE_PARTED, PIPE_JOINED, PIPE_KEPT, PIPE_WANTING, PIPE_TELLING, PIPE_RESOLVE, PIPE_SETTLE, PIPE_READY, PIPE_OVER, PIPE_SPREAD, PIPE_GRAVEN, PIPE_APART, PIPE_NEAR,
    PIPE_LEVEL, PIPE_OUT, PIPE_MIST_AROUND, PIPE_MIST_ON, PIPE_MIST_EYE, PIPE_MIST_DOWN, PIPE_MIST_EVEN, PIPE_GOES_BOXES, PIPE_HAIR_BOXES, PIPE_FAR_DOWN, PIPE_MOTES, PIPE_RELIEF, PIPES } Pipe;
/// What a picture has that others have not: one without is not to pay for it, and has programs without it.
enum { WITH_AIR = 1, WITH_GOING = 2, WITH_HAIR = 4, WITH_SKY = 8, WITH_GLOWS = 16, WITHS = 32 };
/// How many items a group of it has, and how many it does in a millisecond before that is known better: of paths, the steps of them all.
typedef struct { const char *entry; uint32_t wide; double pace; } GpuPipe;
extern const GpuPipe gpu_pipes[PIPES];
/// Which other kind of picture has the same program, that one or another.
uint32_t gpu_alike(Pipe p, uint32_t with);
/// The words of one, `with` as `gpu_alike` has it.
Ids gpu_words(Mem *m, Pipe p, uint32_t with);
/// Lists of the film a program may use, all of them in one group: the film's own, then the cleaning's.
enum { GPU_FILM = 8, GPU_CLEANS = 10, GPU_SCENE = 7 };
typedef struct {
    VkDescriptorSetLayout scene, film, cleans;
    VkPipelineLayout paths, clean;
    VkPipeline made[PIPES][WITHS];
    VkPipelineCache cache;
    Bytes file;                // where the cache is kept: empty for nowhere
    bool new;
} GpuPipes;
void gpu_pipes_open(Vk *v, GpuPipes *p, Mem *m);
void gpu_pipes_close(Vk *v, GpuPipes *p);
/// Makes those of these that are not made yet, all at once.
void gpu_ready(Vk *v, GpuPipes *p, const Pipe *all, size_t n, uint32_t with, unsigned threads);
VkPipeline gpu_get(Vk *v, GpuPipes *p, Pipe pipe, uint32_t with);
void gpu_keep(const Vk *v, GpuPipes *p);

// ---- store.c: what stays on the card from one picture to the next
/// Words each list begins at a multiple of: whole points of three numbers and whole rows of four.
enum { GPU_STEP = 12, GPU_TREE = 120 };
typedef struct { GpuKey key; uint32_t at, words; uint64_t used; } GpuKept;
LIST(GpuKept, GpuKepts);
typedef struct { GpuKey key; VkTree tree; uint64_t bytes, used; } GpuGrown;
LIST(GpuGrown, GpuGrowns);
typedef struct { GpuKey key; uint64_t is; } GpuFact;
LIST(GpuFact, GpuFacts);
typedef struct {
    VkRoom heap;
    VkGaps free, own;          // where nothing is, in order and none next to another; lists of this picture alone
    GpuKepts lists;
    GpuGrowns trees;
    GpuFacts facts;            // things worked out about lists that need not be again
    uint64_t now, most;
} GpuStore;

// ---- card.c: the one card
typedef enum { ROOM_SUMS, ROOM_WANTS, ROOM_LIST, ROOM_TILES, ROOM_POOL_SUMS, ROOM_POOL, ROOM_COUNTS, ROOM_ROOMS, ROOM_BOXES, ROOM_WAYS, ROOM_UNSURE, ROOM_TINT, ROOM_TINT2, ROOM_LIGHT, ROOM_LIGHT2, ROOM_DIM,
    ROOM_DIM2, ROOM_TOLD, ROOM_HAIR_BOXES, ROOM_SETUP, ROOM_INSTS, ROOM_GEOS, ROOM_MATS, ROOM_LAMPS, ROOM_AIR, ROOM_ASKS, ROOM_READ, ROOM_READ_COUNTS, ROOM_READ_ROOMS, ROOMS } GpuWhat;
/// What a picture's pieces of work held the card for: of the least that is asked for at once elsewhere, how much is here; and how many after
/// one another held it far too long though they were as small as they get.
typedef struct { double least; uint32_t slow; } GpuHeld;
#define GPU_LEAST (1. / 64.)
typedef struct GpuCard {
    struct GpuCard *before;    // the one that was given up before this one, which never answered
    Mem mem;
    Vk vk;
    GpuStore store;
    VkRoom rooms[ROOMS];
    GpuPipes pipes;
    double pace[PIPES];        // what each does in a millisecond, as last seen
    double step;               // how long one step of a path takes, in milliseconds, where they are too few to keep the card busy
    GpuHeld held;
    // The picture at hand: whether it cannot be drawn here, and why, and who may call it off.
    bool bad;
    Wrong no;
    const Stop *stop;
} GpuCard;
bool gpu_well(const GpuCard *c);
/// This picture is not for the card: the first reason counts. Always false.
bool gpu_no(GpuCard *c, const char *how, ...) __attribute__((format(printf, 2, 3)));
bool gpu_took(GpuHeld *h, double ms, Wrong *w);
static inline bool gpu_too_long(const GpuHeld *h) { return h->slow >= 4; }
bool gpu_left(const GpuCard *c);
uint64_t gpu_budget(const GpuCard *c);
uint64_t gpu_bytes(const GpuCard *c);
void gpu_free(GpuCard *c);
/// Room for so many bytes, whatever was in it before; and filled with this.
VkRoom gpu_room(GpuCard *c, GpuWhat name, uint64_t bytes);
VkRoom gpu_filled(GpuCard *c, GpuWhat name, const void *p, uint64_t bytes);
typedef struct { VkRoom of; uint64_t from, many; } GpuPart;
/// These read back one after another: there until the same room is asked for again. Null: it could not be.
const void *gpu_read(GpuCard *c, GpuWhat name, const GpuPart *parts, size_t n);
/// Only for tests: the card as it is held, or null and why.
GpuCard *gpu_hold(const Stop *stop, Wrong *w);
void gpu_let(GpuCard *c);
/// Only for tests: a list as the last picture left it, `which` of GpuWhat or the heap past them. Its bytes; put there when `room` is them all.
uint64_t gpu_seen(uint32_t which, uint64_t room, uint8_t *out);

void gpu_store_open(GpuCard *c);
void gpu_store_empty(GpuCard *c);
uint64_t gpu_store_bytes(const GpuCard *c);
void gpu_store_next(GpuCard *c, uint64_t most);
/// A list that is this picture's alone; where it lies, in words.
uint32_t gpu_own(GpuCard *c, const void *words, size_t n);
static inline uint32_t gpu_own_some(GpuCard *c, const void *words, size_t n) { return n ? gpu_own(c, words, n) : 0; }
/// A list by what is in it, sent if it is not there.
uint32_t gpu_list(GpuCard *c, const void *p, size_t bytes, GpuKey *key);
/// One that is made from others, by what it is made of: false when it has to be, and is then to be laid by `gpu_lay`.
bool gpu_there(GpuCard *c, const GpuKey *key, uint32_t *at);
uint32_t gpu_lay(GpuCard *c, const GpuKey *key, const void *p, size_t bytes);
bool gpu_fact(const GpuCard *c, const GpuKey *key, uint64_t *is);
void gpu_know(GpuCard *c, const GpuKey *key, uint64_t is);
/// A tree by its name, which is then this picture's; or null.
VkTree *gpu_grown(GpuCard *c, const GpuKey *key);
/// Room for one over these parts.
bool gpu_plant(GpuCard *c, const GpuKey *key, const VkFaces *parts, uint32_t n);

// ---- load.c
typedef struct {
    uint32_t size[2], seed, depth;
    V3 at; uint32_t flat;
    V3 right; float lens;
    V3 up; float focus;
    V3 back; float clamp;
    float sees[2], off[2];
    V3 behind; float exposure;
    V3 about; float spin;
    V3 shift; float pan_x;
    V3 pool_mid; float pool_reach;
    uint32_t flags, lights, groups; float pan_y;
    float catch_z, catch_color, world_mean, world_turn;
    V3 world_even; uint32_t world_px;
    uint32_t world_wide, world_high, world_rows, world_cols;
    uint32_t table, pool_mask, samples, tiles;
    float noise, goes_wide; uint32_t band_top, band_rows;
    V3 goes_lo; uint32_t steps;
    V3 goes_hi; uint32_t movers;
    float pixel[2]; uint32_t hair, plate;
    uint32_t far, glows, pad[2];
} GpuSetup;
_Static_assert(sizeof(GpuSetup) == 320, "as base.wgsl has it");
enum { ON_CAUSTICS = 1, ON_SEE_WORLD = 2, ON_ASKS = 4, ON_EVEN = 8, ON_CATCH = 16, ON_POOL = 32, ON_MOVES = 64, ON_LIT_SEEN = 128, ON_CLEANS = 256, ON_TRIS_GO = 512, ON_HAZE = 1024, ON_AIR_READY = 2048,
    ON_EYE_GOES = 4096, ON_NET = 8192, ON_GLOWS_GO = 16384 };

/// Something that goes about: which of the picture's things it is on the card, and how many triangles it has.
typedef struct { uint32_t inst, faces; bool seen; } GpuGoer;
LIST(GpuGoer, GpuGoers);
typedef struct { GpuGoers all; uint32_t steps; Ids words; V3 lo, hi; } GpuGoing;
typedef struct { uint32_t parts; GpuKey key; bool grown; } GpuCombed;
/// Clouds and layers of haze there is room for in the programs.
enum { GPU_CLOUDS = 8, GPU_BOX = 32 };
typedef struct { V3 lo; uint32_t at; V3 per; uint32_t pad0, n[3], pad1; } GpuRoom;
typedef struct { V3 color; float thick; V3 far; uint32_t turns; float low[2]; uint32_t lies_low; float uneven, billows, seed; uint32_t pad[2]; } GpuLayer;
typedef struct {
    V3 lo; float step; V3 hi; float much; V3 color; float ahead; V3 hot; float glow; V3 warm; uint32_t light;
    uint32_t n[3], thick, soft_n[3], soft, wide[3], blocks, heat, flame, pad[2];
    GpuRoom eye, lamps, rest;
} GpuHung;
typedef struct { uint32_t many, new, other, rays; } GpuWorks;
/// `Air` of wgsl/air.wgsl.
typedef struct {
    V3 mid; float reach; V3 from; float long_; V3 way; float ahead;
    uint32_t layers, hung, stir, some, net_n[3], net;
    float net_near, net_far; uint32_t rays, lights, new, other, pad[2];
    GpuRoom lamps, rest;
    GpuWorks works[GPU_CLOUDS + 1];
    GpuLayer layer[GPU_CLOUDS];
    GpuHung cloud[GPU_CLOUDS];
} GpuBare;
_Static_assert(sizeof(GpuRoom) == 48 && sizeof(GpuLayer) == 64 && sizeof(GpuHung) == 288 && sizeof(GpuBare) == 3168, "as air.wgsl has them");
typedef struct { GpuBare air; VkRoom at; uint64_t places; size_t rounds; uint32_t was[GPU_CLOUDS + 1][2], columns; bool shafts; uint32_t first, many; } GpuHanging;
typedef struct { uint32_t light, flame; } GpuFire;
LIST(GpuFire, GpuFires);
typedef struct {
    GpuSetup setup;
    VkTree over;
    VkPuts puts;               // what stands in the tree over all: more comes to it once what goes about has its own
    VkRoom insts, geos, mats, lamps;
    GpuHanging air;
    GpuGoing going;
    bool haired;
    GpuCombed hair;
    size_t still;
    uint32_t lines;            // where the lines of its effects lie
    Notes notes;
    VkTree *goers; size_t n_goers;
} GpuLoaded;
/// Puts the things of a picture on the card. `m`: what is to stay as long as the picture is at hand; `notes`: its words' own memory.
bool gpu_load(GpuCard *c, const GpuJob *job, Mem *m, Mem *notes, GpuLoaded *out);

// ---- words one after another
static inline void put_u(Mem *m, Ids *w, uint32_t x) { PUSH(m, *w, x); }
static inline void put_f(Mem *m, Ids *w, float x) { uint32_t b; memcpy(&b, &x, 4); PUSH(m, *w, b); }
static inline void put_v(Mem *m, Ids *w, V3 v) { for (int k = 0; k < 3; k++) put_f(m, w, v.c[k]); }
static inline void put_d(Mem *m, Ids *w, double x) { put_f(m, w, (float)x); }
static inline void put_to(Mem *m, Ids *w, size_t n) { while (w->n < n) PUSH(m, *w, 0u); }

// ---- cover.c, glow.c, air.c, goes.c
uint32_t gpu_cover(GpuCard *c, Mem *m, const GpuCover *of);
uint32_t gpu_water(GpuCard *c, Mem *m, const GpuWater *of);
void gpu_strokes(Mem *m, const GpuGlows *g, const Ids *which, const V3s *light, Ids *out);
uint32_t gpu_shine(GpuCard *c, Mem *m, const GpuGlows *g, uint32_t *lines, GpuFires *fires);
static inline bool gpu_shines_go(const GpuGlows *g) {
    if (g->moments > 1) return true;
    for (size_t i = 0; i < g->n_balls; i++) for (int k = 0; k < 3; k++) if (g->balls[i].goes.c[k] != 0.f) return true;
    return false;
}
bool gpu_hang(GpuCard *c, Mem *m, const GpuJob *job, GpuSetup *s, GpuHanging *out, GpuFires *fires);
bool gpu_goes(const Moments *moments, size_t thing, float least_);
uint32_t gpu_going_add(GpuCard *c, Mem *m, GpuGoing *g, const Moments *moments, size_t thing, GpuGoer goer);
void gpu_going_told(GpuCard *c, GpuGoing *g, GpuSetup *s);
static inline uint64_t gpu_going_boxes(const GpuGoing *g) { uint64_t n = 0; for (size_t i = 0; i < g->all.n; i++) n += g->all.p[i].faces; return n * g->steps; }
bool gpu_combed(GpuCard *c, Mem *m, const GpuHair *h, GpuSetup *s, GpuCombed *out);
static inline uint64_t gpu_combed_boxes(const GpuCombed *h) { return h->grown ? 0 : (uint64_t)h->parts * GPU_BOX; }
VkPut gpu_combed_put(GpuCard *c, const GpuCombed *h);

// ---- shoot.c: work sent in pieces that take a few milliseconds each, so that whoever else uses the card has its turn between them
typedef struct { uint64_t sent; Pipe pipe; double work, at; } GpuPiece;
typedef struct {
    GpuCard *card;
    uint32_t with;             // what the picture has, by which its programs are chosen
    VkGroup scene, film, cleans[3];
    VkRoom films[GPU_FILM - 1], counts;
    GpuPiece flying[16];
    size_t n;
    double last;               // when the last piece was done
} GpuRun;
typedef struct { Pipe pipe; uint32_t say[4], groups; } GpuShort;
LIST(GpuShort, GpuShorts);
bool gpu_draw(GpuCard *c, Mem *m, const GpuJob *job, GpuDone *out);
/// Works through `many` items, about `each` samples of each, a piece at a time. False when the time ran out (`until`, 0: never), or it went
/// wrong.
bool gpu_follow(GpuRun *r, Pipe pipe, uint32_t many, uint32_t each, const uint32_t say[3], double until);
/// Short pieces one after another, each with what is said to it and its number of groups.
void gpu_steps(GpuRun *r, const GpuShorts *all);
void gpu_landed(GpuRun *r);
/// The film's lists and one more, as the programs are given them.
VkGroup gpu_lists(GpuRun *r, const VkRoom *last);
void gpu_boxes(GpuRun *r, Pipe pipe, const VkGroup *film, const uint32_t say[4], const uint32_t groups[3]);
void gpu_going_grow(GpuRun *r, Mem *m, GpuLoaded *on, const GpuSetup *s, const VkRoom *boxes);
void gpu_combed_grow(GpuRun *r, GpuLoaded *on, size_t at, const VkRoom *boxes);
uint32_t gpu_air_light(GpuRun *r, Mem *m, const GpuHanging *a, const VkRoom *rooms);
void gpu_air_far(GpuRun *r, Mem *m, const GpuHanging *a);
void gpu_flecks(GpuRun *r, Mem *m, const GpuJob *job, const V3s *of, V3s *light);
void gpu_motes(GpuRun *r, Mem *m, const GpuJob *job, Mem *keep, GpuMotes *out);
void gpu_relief(GpuRun *r, const uint32_t of[2], const float span[2], Mem *keep, RenderRelief *out);
