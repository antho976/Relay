// For paint.c and carpet.c: how coats are written down there. Each function has a `Mem *m` where these are used.
#pragma once
#include "mats/mats.h"
#include "model/skin.h"
#include "room/paint.h"
#include "stuff/made.h"

#define IS(t, word) recipe_is(t, word)
#define C(hex) made_hex(hex)
#define DIM made_dim
#define LIT made_lit
#define AXIS(k) ((RField){.is = FIELD_AXIS, .axis = k})
#define EDGE(x) ((RField){.is = FIELD_EDGE, .edge = x})
#define CAVITY(x) ((RField){.is = FIELD_CAVITY, .cavity = x})
#define FACING(x, y, z) ((RField){.is = FIELD_FACING, .facing = {{x, y, z}}})
#define BALL(at_, r_) ((RField){.is = FIELD_BALL, .ball = {at_, r_}})
#define PART ((RField){.is = FIELD_PART})
#define ALL_MOST(a, b, c) MOST(MOST(a, b), c)
/// A pattern with as many layers as the pixels show, and what else is said of it.
#define NOISE(kind_, size_, seed_, ...) ({ RPattern p_ = made_pattern(PATTERN_KIND_##kind_, size_); p_.octaves = 0; p_.seed = seed_; ((void)p_.octaves, ##__VA_ARGS__); made_noise(p_); })
#define LONG(x, y, z) p_.stretch = d3(x, y, z)
#define CLOUD(size, rough_, seed) room_cloud(size, rough_, seed)
static inline RField room_cloud(double size, double rough, uint32_t seed) {
    return made_noise((RPattern){.kind = PATTERN_KIND_FBM, .size = size, .seed = seed, .stretch = {{1., 1., 1.}}, .share = 0.5, .rough = rough, .warp = 0.3, .laid = LIE_MODEL});
}
#define OFF(f, by) BY(PLUS(f, NUM(-0.5)), by)                            // about its middle, so many times as strong
#define CURVE(f, ...) ({ const D2 at_[] = {__VA_ARGS__}; (RField){.is = FIELD_CURVE, .curve = {made_box(m, f), {.p = made_copy(m, at_, sizeof at_ / sizeof *at_, sizeof *at_), .n = sizeof at_ / sizeof *at_, .cap = sizeof at_ / sizeof *at_}}}; })
#define P(x, y) {{x, y}}
#define D(x, y, z) {{x, y, z}}
#define FLOAT_OF(x) ((RRealOpt){true, x})
/// The coats of a ready material with what is said of it here; none when there is none of that name.
#define READY(name, look, ...) ({ MatsLook k = look; __VA_ARGS__ room_ready(m, name, k); })
static inline RLayers room_ready(Mem *m, const char *name, MatsLook k) { RLayers v = {0}; mats_made(m, recipe_words(name), &k, &v); return v; }
#define COLOR(c_) k.color = (RD3Opt){true, c_};
#define KIND(c_) k.kind = (RTextOpt){true, recipe_words(c_)};
#define ROUGH(x) k.rough = FLOAT_OF(x);
#define RUST(x) k.rust = FLOAT_OF(x);
#define UNDER(x) k.under = recipe_words(x);
#define WOVEN(x) k.weave = recipe_words(x);
#define PUT(...) PUSH(m, v, (RLayer){__VA_ARGS__})

RLayers room_rug(Mem *m, const RoomLooks *l);
RLayers room_hide(Mem *m, const RoomLooks *l);
