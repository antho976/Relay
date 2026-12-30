// For the .c files of this folder alone: the words the ready materials are written in. Each function has a `Mem *m` and its `const MatsLook *l`
// where these are used.
#pragma once
#include "mats/mats.h"
#include "stuff/made.h"

// ---- fields
#define AO(x) ((RField){.is = FIELD_AO, .ao = x})
#define EDGE(x) ((RField){.is = FIELD_EDGE, .edge = x})
#define CAVITY(x) ((RField){.is = FIELD_CAVITY, .cavity = x})
#define THIN(x) ((RField){.is = FIELD_THIN, .thin = x})
#define STANDS(x) ((RField){.is = FIELD_PROUD, .proud = x})
#define RIM(x) ((RField){.is = FIELD_RIM, .rim = x})
#define RAISED(w, b) ((RField){.is = FIELD_RAISED, .raised = {w, b}})
#define SUNK(w, b) ((RField){.is = FIELD_SUNK, .sunk = {w, b}})
#define BESIDE(far_) ((RField){.is = FIELD_BESIDE, .beside = {.r = far_}})
#define AXIS(k) ((RField){.is = FIELD_AXIS, .axis = k})
#define FLAT(k) ((RField){.is = FIELD_FLAT, .flat = k})
#define UP ((RField){.is = FIELD_FACING, .facing = {{0., 0., 1.}}})
#define PART ((RField){.is = FIELD_PART})
#define SEWN(of_, what) ((RField){.is = FIELD_SEWN, .sewn = {.kind = of_, .is_ = {.is = what}}})
#define LOOSE LESS(NUM(1.), SEWN(SEWN_KIND_HEM, SEWN_IS_CLOTH))       // 1 on what is no garment: only there is wear found by how sharp an edge is
/// 1 near a garment's hems, cuffs and pockets, where hands and the ground are, a fifth elsewhere on it; 1 on all else.
#define HANDLED MOST(LOOSE, PLUS(BY(MOST(STEPS(SEWN(SEWN_KIND_HEM, SEWN_IS_OFF), 0.058, 0.015), STEPS(SEWN(SEWN_KIND_EDGE, SEWN_IS_OFF), 0.04, 0.01)), 0.8), NUM(0.2)))
#define UP_DOWN BY(STEPS(UP, 0.5, -0.8), 0.12)                         // water gathers below what hangs over and runs off what faces up
/// What nothing rubs: under laps, in corners, behind rims.
#define LOW PLUS(PLUS(BY(STEPS(TURNED(AO(0.05)), 0.1, 0.8), 0.55), BY(CAVITY(0.014), 0.6)), BY(MARKED("low"), 0.4))
#define BETWEEN(t, a, b) PLUS(NUM(a), BY(t, (b) - (a)))
#define CURVE(f, ...) ({ const double points_[][2] = {__VA_ARGS__}; mats_curve(m, f, points_, sizeof points_ / sizeof *points_); })
#define STAIRS(f, wide_, ...) ({ const double at_[] = {__VA_ARGS__}; mats_stairs(m, f, wide_, at_, sizeof at_ / sizeof *at_); })
typedef struct { RField f; double k; } MatsPart;
/// Fields added up round their middles: each `{field, how much}` moves the sum off .5.
#define SUM(...) ({ const MatsPart parts_[] = {__VA_ARGS__}; mats_sum(m, parts_, sizeof parts_ / sizeof *parts_); })
RField mats_curve(Mem *m, RField f, const double (*of)[2], size_t n);
RField mats_stairs(Mem *m, RField f, double wide, const double *at, size_t n);
RField mats_sum(Mem *m, const MatsPart *of, size_t n);

// ---- patterns, each larger or smaller by the material's own scale and with its own seed
#define PATTERN(base, ...) ({ RPattern p_ = base; __VA_ARGS__ p_; })
#define OF(kind_, size_, k_) mats_pattern(l, kind_, size_, k_)
RPattern mats_pattern(const MatsLook *l, RPatternKind kind, double size, uint32_t k);
#define PLAIN(...) made_noise(OF(__VA_ARGS__))
#define FINE(p) made_noise(mats_fine(p))                               // what a fine tile draws where there is one: painted only with `grain=False`
static inline RPattern mats_fine(RPattern p) { p.fine = true; return p; }
#define CLOUD(size_, gain_, warp_, k_) mats_long(l, size_, d3(1., 1., 1.), gain_, warp_, k_)
#define LONG(...) mats_long(l, __VA_ARGS__)
#define VEIN(...) mats_vein(l, __VA_ARGS__)
#define GRIT(...) mats_grit(l, __VA_ARGS__)
#define HOLES(...) mats_holes(l, __VA_ARGS__)
#define HAIR(...) mats_hair(l, __VA_ARGS__)
#define LAID(...) mats_laid(l, __VA_ARGS__)
#define DRAWN(...) mats_drawn(l, __VA_ARGS__)
#define SCRATCHES(...) mats_scratches(l, __VA_ARGS__)
/// Noise from `size` down to the pixels, longer along x, y and z: `gain` .5 is cloud and .75 is stone; half of it lies over .5, a sixth over
/// .66, one in forty over .82.
RField mats_long(const MatsLook *l, double size, D3 stretch, double gain, double warp, uint32_t k);
RField mats_vein(const MatsLook *l, double size, double gain, double warp, uint32_t k);        // thin lines that wander and branch: 1 on one
RField mats_grit(const MatsLook *l, double size, double share, uint32_t k);                    // grains: step(.58, .8) is the light ones, step(.42, .2) the dark
RField mats_holes(const MatsLook *l, double size, double share, uint32_t k);                   // with ragged rims
RField mats_hair(const MatsLook *l, double size, double length, double gain, double warp, uint32_t k);     // fibres down to the pixels
/// Lines along the piece's own surface, the way its grain runs there: a brush's, a pile's, a thread's. `length` under 1 is across it.
RField mats_laid(const MatsLook *l, double size, double length, double gain, double warp, uint32_t k);
/// Long thin lines along the grain of each piece: through the solid they would break up wherever a side leans.
RField mats_drawn(const MatsLook *l, double size, double length, double gain, double warp, uint32_t k);
RField mats_scratches(const MatsLook *l, double size, double wide, double share, uint32_t k);
#define WORN(...) mats_worn(m, l, __VA_ARGS__)
#define PROUD mats_proud(m)
#define LENGTHS(k) mats_lengths(m, l, k)
#define RUBBED(...) mats_rubbed(m, l, __VA_ARGS__)
#define HIDDEN(reach) mats_hidden(m, l, reach)
#define PATCHES(...) mats_patches(m, l, __VA_ARGS__)
RField mats_worn(Mem *m, const MatsLook *l, double wide, double patch);
RField mats_proud(Mem *m);
RField mats_lengths(Mem *m, const MatsLook *l, uint32_t k);
RField mats_rubbed(Mem *m, const MatsLook *l, double wide, uint32_t k);
RField mats_hidden(Mem *m, const MatsLook *l, double reach);
RField mats_patches(Mem *m, const MatsLook *l, double size, double share, uint32_t k);

// ---- colours
#define DIRT "#2a251d"                                                 // grime of old
#define OWN(c) (l->color.is ? l->color.v : made_hex(c))
#define OR(x, own_) ((x).is ? (x).v : (own_))
#define ROUGH(x) OR(l->rough, x)
#define KIND_OR(x) (l->kind.is ? l->kind.v : recipe_words(x))
#define COLOURS(...) ({ const D3 of_[] = {__VA_ARGS__}; (D3s){.p = made_copy(m, of_, sizeof of_ / sizeof *of_, sizeof *of_), .n = sizeof of_ / sizeof *of_, .cap = sizeof of_ / sizeof *of_}; })
#define RAMPS(f, of) ({ const D3s all_ = of; made_ramp(m, f, all_.p, all_.n); })
/// Lighter or darker, and nearer grey.
static inline D3 mats_shade(D3 c, double by, double gray) {
    double g = 0.2126 * c.c[0] + 0.7152 * c.c[1] + 0.0722 * c.c[2];
    return d3(within((c.c[0] + (g - c.c[0]) * gray) * by, 0., 1.), within((c.c[1] + (g - c.c[1]) * gray) * by, 0., 1.), within((c.c[2] + (g - c.c[2]) * gray) * by, 0., 1.));
}
#define shade mats_shade
static inline D3 mats_dim(D3 c, double k) { return d3(least(c.c[0] * k, 1.), least(c.c[1] * k, 1.), least(c.c[2] * k, 1.)); }
static inline D3 mats_dim3(D3 c, D3 k) { return d3(least(c.c[0] * k.c[0], 1.), least(c.c[1] * k.c[1], 1.), least(c.c[2] * k.c[2], 1.)); }

// ---- coats
#define LAYER(...) ((RLayer){__VA_ARGS__})
#define ADD(v, ...) PUSH(m, v, LAYER(__VA_ARGS__))
#define BUT(base, ...) ({ RLayer x_ = base; __VA_ARGS__ x_; })
#define LAYERS(...) ({ const RLayer of_[] = {__VA_ARGS__}; (RLayers){.p = made_copy(m, of_, sizeof of_ / sizeof *of_, sizeof *of_), .n = sizeof of_ / sizeof *of_, .cap = sizeof of_ / sizeof *of_}; })
#define STAIN(c, on_) LAYER(.color = ONE(c), .mask = MAYBE(on_), .multiply = true)
/// A coat with a fine tile of its own (stuff/grain.h): what is under it no longer shows its.
#define ON(tile, ...) mats_on(l, tile, LAYER(__VA_ARGS__))
#define ON_IT(tile, layer) mats_on(l, tile, layer)
RLayer mats_on(const MatsLook *l, const char *tile, RLayer x);
#define GRAIN_OF(tile, large) mats_grain(tile, large)
RU8RealOpt mats_grain(const char *tile, double large);
#define coat(...) mats_coat(__VA_ARGS__)
RLayer mats_coat(Mem *m, D3 c, double rough, double metal, RField mask);
#define dull_in(...) mats_dull_in(__VA_ARGS__)
RLayer mats_dull_in(Mem *m, double rough, RField mask);
/// Dark flecks and light ones of one lot of grains; `on`: only there.
RLayers mats_flecks(Mem *m, RField grit, D3 dark, D3 light, double by, const RField *on);
#define flecks(m, ...) mats_flecks(m, __VA_ARGS__, NULL)
void mats_join(Mem *m, RLayers *v, RLayers more);
#define join mats_join
void mats_put_in(Mem *m, RLayers *v, size_t at, RLayer x);
#define put_in mats_put_in
/// The kind asked for, of those a material has; `usual` when none of them is.
Text mats_kind_of(const MatsLook *l, const char *name, const char *usual);
/// The same look but for what is said here.
#define LOOK(...) ({ MatsLook *k_ = made_copy(m, l, 1, sizeof *l); __VA_ARGS__ (const MatsLook *)k_; })

// ---- the stuffs: one function each, or a table of a file's own
typedef struct { const char *name; RLayers (*of)(Mem *m, const MatsLook *l, Text name); } MatsStuff;
extern const MatsStuff mats_of_stone[], mats_of_metal[], mats_of_cloth[], mats_of_wood[], mats_of_wild[], mats_of_more[], mats_of_fired[], mats_of_film[];   // a NULL after the last
/// What the years do to any stone, brick, plaster or fired clay whose own colour is `c`.
RLayers mats_aged(Mem *m, const MatsLook *l, D3 c, double moss);
RLayers mats_wet(Mem *m, const MatsLook *l, double soaks);             // water, soaked in and standing on it
#define aged(m, l, c, moss) mats_aged(m, l, c, moss)
/// The metals that do not rust, in the colour and roughness `l` says; false for any other.
bool mats_sound(Mem *m, const MatsLook *l, Text name, RLayers *out);

Text mats_low(Mem *m, Text t);         // said.c: in small letters
