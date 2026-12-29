// Land as heights, and the water and the ways on it: src/world/land.rs, course.rs, spill.rs, water.rs.
#pragma once
#include "road/net.h"
#include "world/ground.h"

/// One leap of a stream: how far down it, over how many metres its rock goes down there, and how high it is.
typedef struct { float at, run, high; } Leap;
LIST(Leap, Leaps);
/// A line on the map with how high it is all along.
typedef struct {
    V2s p;                                  // two at least
    Floats z, half;
    float step, ragged;                     // metres from one place to the next; how far its lips run up and down stream from side to side
    uint32_t seed;
    Leaps leaps;                            // where it leaps, how high its first stretch lies and how much a stretch goes down a metre
    float first, gentle, width;
} Course;
LIST(Course, Courses);
/// Still water: its middle at its height, and how far it goes each way round.
typedef struct { V3 at; Floats rim; } Still;
LIST(Still, Stills);
/// A stone that lies in or by the water: its middle, half its size each way, how it is turned, which of a few it is, under which height it is wet.
typedef struct { V3 at, half; float yaw, wet; uint8_t kind; } Boulder;
LIST(Boulder, Boulders);
/// Where water falls to, how far it fell and half how wide it is.
typedef struct { V3 at; float high, half; } Splash;
LIST(Splash, Splashes);
/// `n` a side, row by row from the least x and y; `step` metres from one to the next.
typedef struct {
    size_t n;
    float step;
    Floats h, flow, soil, rock;             // how much runs over a place, how much soil lies there and how bare its rock is, 0 to 1
    Floats wet, way;                        // where water stands or has just been, and where a path goes; none of either on land without them
    Courses lines;
    Stills stills;
    bool lake;
    float level;                            // of the lake
    Splashes feet;
    Boulders stones;
    RoadNet roads;
} Ground;

// ---- course.c
#define COURSE_OVER 1.16f                   // how far past its shore its top goes, times how wide it is
float brook_long(const Course *c);
V2 brook_place(const Course *c, float s);
V2 brook_way(const Course *c, float s);                         // the way it goes there, a metre of it
float brook_half(const Course *c, float s);
float brook_high(const Course *c, float s);
float brook_shift(const Course *c, V2 p);                       // how much farther down than it is a place counts, so that no lip is straight
V2 brook_across(const Course *c, float s, float x);             // the place `x` metres to the left of it, `s` metres down
size_t brook_after(const Course *c, float s);                   // how many leaps are behind a place
float brook_flat(const Course *c, float s, size_t k);           // how high its water is after `k` leaps, as if that stretch went on for ever
float still_out(const Still *w, float a);
bool brook_none(const RLandMarks *a);
Why brook_lay(Mem *m, Ground *g, const RLandMarks *all, uint32_t seed, unsigned threads);
/// How near a place of the map is to a line, where it is near at all: metres to it, and how far down it that is.
typedef struct { size_t i; float d, at; } BrookNear;
LIST(BrookNear, BrookNears);
BrookNears brook_beside(Mem *m, const Ground *g, const Course *c, float reach);
Floats brook_off(Mem *m, Floats mark, size_t n, float step);    // how far each place of the map is from where a mark is, in metres

// ---- land.c
float terra_at(const Ground *g, double x, double y);            // how high it is at a place, x and y from its middle in metres
Ids terra_drains(Mem *m, const Ground *g, unsigned threads);    // where water goes from each place
/// The land, raised or as it is kept; `held`: hand it back to `terra_done` when `out` is not looked at any more.
Why terra_of(Mem *m, const RLand *l, const WorldNeeds *needs, const Ground **out, int *held);
/// A land as bytes, and back; false when they are none.
void terra_pack(Mem *m, Bytes *to, const Ground *g);
bool terra_unpack(Mem *m, ShelfRead *r, Ground *out);
void terra_done(const WorldNeeds *needs, int held);
Why land_mesh(Mem *m, const RLand *l, uint8_t level, const WorldNeeds *needs, Mesh *out);

// ---- water.c
/// Points in rows, joined; each with what its colour says.
typedef struct { size_t from; float much; } SmallFrom;
LIST(SmallFrom, SmallFroms);
typedef struct {
    Mem *m;
    V3s p;
    V2s uv;
    Floats white, fast;
    SmallFroms small;                       // from which point on it is how small a water: 0 a river, a half a brook, 1 a film over a step
    Tris tris;
} Sheet;
uint32_t pane_put(Sheet *s, V3 p, V2 uv, float white, float fast);
/// Rows of as many points each, a row under the one before and its first point on the left, on the side it is seen from.
void pane_rows(Sheet *s, uint32_t first, size_t rows, size_t across);
Why waters_mesh(Mem *m, const RGrownWater *w, uint8_t part, uint8_t level, const WorldNeeds *needs, Mesh *out);
Why falls_feet(Mem *m, const RWaterFalls *f, const WorldNeeds *needs, Splashes *out);      // places of spray: where, how wide (`high`), how much (`half`)

// ---- spill.c
void spill_stones(Mem *m, const Course *c, const Ground *g, float much, uint32_t seed, Boulders *out);
Why spill_pile(Mem *m, Boulders all, uint8_t level, unsigned threads, Mesh *out);
enum { SPILL_DOWN = 48 };                   // as many places down each thread
/// Where one thread of the water is as it falls, how long it has been under way, and how hard it was just met.
typedef struct { V3 p; float t, hard; } Fleck;
LIST(Fleck, Flecks);
typedef struct { Flecks at; size_t n; Floats from, to, wet; uint32_t seed; V2 way; float high; } Spill;     // `n` threads
Spill spill_of(Mem *m, const Course *c, const Ground *g, size_t k, Floats xs, Floats after, uint32_t seed);
V3 spill_clear(const Spill *s, size_t j, float u, float *white);
void spill_white(const Spill *s, Sheet *to, float wide_, float less);

static inline float noise2(float x, float y, float z, uint32_t seed) { return noise_smooth(v3(x, y, z), seed, (Wrap){0}); }
static inline float signumf(float x) { return x != x ? x : copysignf(1.f, x); }
/// A number as `{}` prints it.
const char *wild_shown(Mem *m, double x);
const char *wild_shownf(Mem *m, float x);
// ---- terrain.c
typedef struct { Text name; Bytes data; } LandFile;
LIST(LandFile, LandFiles);
/// The land as an engine's own terrain takes it: heights in 16 bits, a mask for each kind of ground, and in `said` the scale and place that
/// make it as large as the recipe says.
Why land_written(Mem *m, Text name, const RLand *l, const WorldNeeds *needs, LandFiles *out, JsonOut *said);
