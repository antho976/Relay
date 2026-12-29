// What the files of c/trod share.
#pragma once
#include "tex/noise.h"
#include "trod/trod.h"
#include "world/in.h"

#define BIG 1e9f                            // no sole there
/// What a ground does, dry and wet through (the first and the last of each two).
typedef struct {
    float rim[2];                           // the share of what was pressed away that lies beside it
    float steep[2];                         // how steep a wall of it stands: metres up a metre
    float reach[2];                         // how far its rim goes, for how much lies there
    float deep[2];                          // how far a man's boot goes in, metres
    float dull[2];                          // metres of a sole's fine form that are lost
    float lumps[2];                         // how broken its rim is
    float drag[2];                          // how far a foot wipes the walls before and behind as it comes and goes, in depths
    float flow[2];                          // how far it runs together again after, metres
    float sticks[2];                        // metres its floor is torn up as the foot leaves
} Soft;
typedef struct { size_t x0, y0, nx, ny; } Zone;
typedef struct {
    Mem *m;
    unsigned threads;
    uint32_t seed;
    int kind;
    float wet;
    Soft s;                                 // as wet as it is: the first of each two alone
    size_t nx, ny;
    float dx, dy, lo[2];                    // how far apart its places are, and where the first is
    Floats h, base, before;                 // as high as it is; the land under it; and as it was where things lie in it now
    Floats pack;                            // how trodden, 0 to 1
    Flags held;                             // under what lies there and stays
    TrodSum sum;
} Bed;
static inline float trod_bed_x(const Bed *b, size_t x) { return b->lo[0] + (float)x * b->dx; }
static inline float trod_bed_y(const Bed *b, size_t y) { return b->lo[1] + (float)y * b->dy; }
/// The places from `lo` to `hi`, in metres, that are on it; none: `nx` 0.
Zone trod_bed_zone(const Bed *b, V2 lo, V2 hi);
static inline float luck(uint32_t seed, uint32_t i, uint32_t k) { return noise_unit(noise_hash((int32_t)i, (int32_t)k, 11, seed)); }
/// 1/2 + 1/4 + 1/8 .. of finer and finer noise.
static inline float fbm(V3 p, uint32_t seed, int times) { float o = 0.f, k = 1.f; for (int i = 0; i < times; i++) { k *= 0.5f; o += k * noise_smooth(p, seed + 17 * (uint32_t)i, (Wrap){0}); p = mul(p, 2.03f); } return o; }
static inline float ramp(float a, float b, float x) { float t = withinf((x - a) / (b - a), 0.f, 1.f); return t * t * (3.f - 2.f * t); }

// ---- sole.c: what is under a foot, and under a wheel
typedef struct { float at[2], r[2], turn, z, round; } Pad;            // a rounded cushion: how high its lowest place is, and how round it is
LIST(Pad, Pads);
typedef struct {
    const char *name;
    uint8_t legs;
    float size, step, wide, out, load;      // metres long; from foot to foot; between left and right; degrees out; how much deeper than a man's boot
    float hind;                             // how large its hind foot is, of the fore
} Beast;
extern const Beast trod_beasts[TROD_FEET];
typedef struct { const char *name; float wide, apart, load, high; } Wheel;      // how wide one is, how far its two are apart (0: one alone), how deep its tread
extern const Wheel trod_rollers[TROD_WHEELS];
typedef struct { int kind; float size; V2s line; Pads pads; float reach[2]; int tread; } Sole;       // line: its outline, for one that has an edge
Sole trod_sole_of(Mem *m, int kind, bool hind, float size, uint32_t seed);
/// How high the underside is over its lowest place, `x` to the outside and `y` ahead of the middle of a right foot; BIG beside it.
float trod_sole_at(const Sole *s, float x, float y);
float trod_tread_at(int wheel, float half, float across, float along);

// ---- press.c
typedef struct { V2 push; bool stays; } Pressed;                          // which way it was pushed off, for a rim that is higher there
void trod_bed_press(Bed *b, Zone z, Floats sole, const Pressed *how);
static inline bool in_range(double v, double lo, double hi) { return v >= lo && v <= hi; }
/// Each place made the mean of those about it, so many to each side, twice over.
void trod_bed_smeared(Mem *m, Floats *v, size_t nx, size_t ny, size_t rx, size_t ry, unsigned threads);
/// How high the ground stands beside what lies there: over each place of a zone, as it is at the nearest place nothing lies on.
Floats trod_bed_beside(Mem *m, const Bed *b, Zone z);

// ---- gait.c
Why trod_gait_over(Bed *b, const RTread *t, uint32_t seed);
// ---- lies.c: what is pressed as it lies, and the dirt it wears
/// The lowest (or, `top`, the highest) of a mesh over each place of a zone; BIG (or -BIG) where there is none.
Floats lies_under(Mem *m, const Bed *b, Zone z, const Mesh *of, bool top);
void lies_in(Bed *b, const Mesh *of);
/// What sticks to it, up to where it was wetted: a skin a little off it, torn along its upper edge.
typedef struct { V3s p, way; Tris tris; } Dirt;
void lies_dirt(Mem *m, const Bed *b, const Mesh *of, float high, float edge, Dirt *out);

// ---- half.c: a map as triangles
/// Right triangles halved wherever a place is farther off them than allowed: `nx` by `ny` places, in blocks `side` places wide (a power of two).
typedef struct { size_t nx, ny, side; Floats off; } Halves;
typedef float (*HalfOff)(const void *of, size_t a, size_t b, size_t mid);    // how far off the middle of a side is; places as y * nx + x
Halves half_of(Mem *m, size_t nx, size_t ny, size_t side, HalfOff off, const void *of, unsigned threads);
/// About so many, never more but for the least it can have.
Tris half_tris(Mem *m, const Halves *h, size_t most);
/// Those that no place is farther off than `off`.
Tris half_within(Mem *m, const Halves *h, float off);
size_t half_count(const Halves *h, float off);
