// What an insect is put together of: hulls through rings, shields that lie on them, spikes, hooks, wings and legs. Each lands on the bone and in
// the stuff that are at hand. Lengths are shares of the body's. Only c/insect asks for these; the kit is called `b`, its `Mem` is `m`.
#pragma once
#include "forge/lists.h"
#include "insect/insect.h"

typedef struct {
    Mem *m; const RInsect *r; InsectBuilt *out;
    const char *on; InsectStuff stuff;
    bool flip;                          // built on the left and put on the right
    float fine;                         // how round what is round is: 1 the usual
    bool downy;                         // the first of its plates has the hair of its trunk
    float ring;                         // told to the paint: which plate this is
    float size; V3 shift;               // all that is put now is `size` times as large, and moved: insect_grown
} Bug;
/// What is put from here on is so many times as large, about a place that stays; `b->size` and `b->shift` as they were before undo it.
typedef struct { float size; V3 shift; } Grown;
static inline Grown insect_grown(Bug *b, V3 about, double by) { Grown was = {b->size, b->shift}; float k = (float)by; b->shift = add(b->shift, mul(about, b->size * (1.f - k))); b->size *= k; return was; }
static inline void insect_ungrown(Bug *b, Grown was) { b->size = was.size; b->shift = was.shift; }
/// Where a place is by now.
static inline V3 insect_put(const Bug *b, V3 p) { p = add(mul(p, b->size), b->shift); return b->flip ? v3(-X(p), Y(p), Z(p)) : p; }
/// The same on both sides: what is in it builds the left.
#define BOTH(b) for (int side_ = 0; side_ < 2 ? ((b)->flip = side_ != 0, true) : ((b)->flip = false); side_++)

void insect_bone(Bug *b, const char *name, const char *parent, V3 at);     // `*` in a name is the side
void insect_end(Bug *b, const char *bone, V3 at);           // where a wing or a case ends, for what trails from there
V3 insect_bone_at(const Bug *b, const char *name);          // as if this side were the left
static inline void insect_on(Bug *b, const char *bone, InsectStuff s) { b->on = bone; b->stuff = s; }
const char *insect_sided(const Bug *b, const char *name);

/// A place on the axis, and how far the skin is from it there: to either side, up and down.
typedef struct { V3 at; float w, up, down; } Ring;
LIST(Ring, Rings);
/// How far out of its usual place the skin is, a share of its size there: `u` along it 0 to 1, `a` round it from the top, radians, below 0 on its right.
typedef float InsectBump(const void *of, float u, float a);
typedef struct { size_t rings, sides; float square; InsectBump *bump; const void *of; float from, to; } Form;      // square: 2 round, more boxy, less keeled; from, to: only that share of it (0 and 0: all)
Ring insect_ring(const Rings *r, float u);                  // between those it is given by, on a curve through them
/// A closed body through them. An end that has no width is round, one that has is cut off flat.
void insect_hull(Bug *b, Rings r, V3 up, Form f);
/// A shield over part of such a body: from `a0` to `a1` round it (degrees from the top to its left), `thick` thick, its rims rolled under.
void insect_shield(Bug *b, Rings r, V3 up, Form f, V2 a, float thick);
/// Plates one after another, each a little under the one before it, on bones of their own: `name` is one with a %zu in it. cuts: where each begins, 0 to 1, and the end.
void insect_plates(Bug *b, Rings r, V3 up, Form f, const char *name, const char *parent, Floats cuts, float lip);
void insect_ball(Bug *b, V3 at, V3 r, V3 way, size_t rings, size_t sides);  // an egg: r across, along `way`, and up
/// Along a line, thinner to its end, which is a point (`tip` 0) or as thick as it says; wide: how much wider than high.
void insect_hook(Bug *b, V3s line, V3 up, float r, float tip, float wide, size_t sides);
void insect_spike(Bug *b, V3 at, V3 way, float long_, float r, V3 toward);  // a thorn: straight, or bent `toward`
/// A string of beads, as feelers and feet are: `n` of them along the line.
void insect_beads(Bug *b, V3s line, V3 up, float r, float tip, size_t n, size_t sides);
/// Part of a limb: from `p` to `q`, r at places along it (share, across, in its plane), its joints round.
typedef struct { float t, w, h; } Girth;
void insect_limb(Bug *b, V3 p, V3 q, V3 up, const Girth *g, size_t n, size_t sides, float bow);

/// A wing by its two edges: how far along it, and where its front and hind edge are there (its own axes: x to its tip, y back, z up).
typedef struct { float x, lead, trail; } Chord;
/// veins: how many run along it; hump: how far its middle stands up, a share of its breadth; frame: how it lies at rest, by which all of it is turned about `at`.
typedef struct { const char *bone, *parent; V3 at; Quat rest, open; float beat, late, veins, hump, thick; bool casing; } WingLay;
void insect_wing(Bug *b, const Chord *c, size_t n, WingLay how, size_t along, size_t across);
void insect_winged(Bug *b, const char *bone, V3 at, V3 span, Quat open, float beat, float late, bool casing);      // one built otherwise

/// Drawn once for each pair; `foot` is where it stands, `slope` how steeply its foot comes down (degrees), `bend` how far each part turns down from
/// the one before it. girth: how thick each is where it begins, and the last where it ends.
typedef struct { int pair; V3 hip; V2 foot; float high, coxa; size_t n; float long_[INSECT_LEG], bend[INSECT_LEG], girth[INSECT_LEG + 1], sole, slope; int look; bool idle; } LegPlan;
enum { LEG_SIX, LEG_SPIDER, LEG_CRAB, LEG_HOPPER };         // look: how the parts are drawn
void insect_leg(Bug *b, LegPlan p, const char *body);

Quat insect_turned(float x, float y, float z);              // degrees about x, then y, then z
static inline float wob(float x, float at, float wide) { float t = (x - at) / wide; return expf(-t * t); }      // 1 at `at`, gone some `wide` off
static inline Rings rings_of(Mem *m, const Ring *r, size_t n) { Rings o = {0}; SIZED(m, o, n); copy(o.p, r, n * sizeof *r); return o; }
#define RINGS(...) ({ const Ring r_[] = {__VA_ARGS__}; rings_of(m, r_, sizeof r_ / sizeof *r_); })
static inline float s_of(double x) { return (float)x; }

float insect_ground(const InsectBuilt *b);       // how low its feet come, before it is put on them
void insect_haired(Mem *m, const RInsect *r, InsectBuilt *b);      // hair.c: on all of it that is Fuzz, and on a spider's legs

// ---- the bodies: six.c, winged.c, eight.c. Each about its own middle, `out->high` over the ground, a body's length 1.
void insect_ant(Bug *b), insect_beetle(Bug *b), insect_bee(Bug *b, bool wasp), insect_fly(Bug *b), insect_mantis(Bug *b), insect_locust(Bug *b);
void insect_scaled(Bug *b, bool moth), insect_dragonfly(Bug *b);
void insect_spider(Bug *b, bool tarantula), insect_scorpion(Bug *b), insect_crab(Bug *b);
