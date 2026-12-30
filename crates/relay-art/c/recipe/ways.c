// The tables of said.def's types, by which way.c walks them.
#include "recipe/recipe.h"

#define COUNT(p) (sizeof(p) / sizeof *(p))
#define F(T, M, H) {#M, offsetof(S_, M), recipe_way_##T, H},
#define V(I, S, T, M) {S, offsetof(S_, M), recipe_way_##T, 0},
#define U(I, S) {S, 0, NULL, 0},
#define PARTED(N, S, IS, H, ...) const Way *recipe_way_##N(void) { typedef N S_; static const WayPart p[] = {__VA_ARGS__}; static const Way w = {.name = S, .is = IS, .how = H, .size = sizeof(S_), .n = COUNT(p), .parts = p}; return &w; }
#define SIMPLE(N, IS, ...) const Way *recipe_way_##N(void) { static const Way w = {.name = #N, .is = IS, .size = sizeof(N), __VA_ARGS__}; return &w; }
#define LATER(N, S) SIMPLE(N, WAY_LATER)
#define KEYED(N, S) const Way *recipe_way_##N(void) { static const Way w = {.name = S, .is = WAY_KEYED, .size = sizeof(N)}; return &w; }
#define MADE(N, S, T) const Way *recipe_way_##N(void) { static const Way w = {.name = S, .is = WAY_MADE, .size = sizeof(N), .of = recipe_way_##T}; return &w; }
#define WORDS(N, S, H, ...) const Way *recipe_way_##N(void) { static const WayPart p[] = {__VA_ARGS__}; static const Way w = {.name = S, .is = WAY_WORDS, .how = H, .size = sizeof(N), .n = COUNT(p), .parts = p}; return &w; }
#define ENUM(N, S, H, ...) PARTED(N, S, WAY_ENUM, H, __VA_ARGS__)
#define LINED ENUM
#define STRUCT(N, S, ...) PARTED(N, S, WAY_STRUCT, 0, __VA_ARGS__)
#define FIELDS(N, ...) PARTED(N, "", WAY_FIELDS, 0, __VA_ARGS__)
#define SPREAD(N, ...) PARTED(N, "", WAY_SPREAD, 0, __VA_ARGS__)
#define TUPLE(N, ...) PARTED(N, "", WAY_TUPLE, 0, __VA_ARGS__)
#define WRAP(N, S, ...) PARTED(N, S, WAY_WRAP, BARE, __VA_ARGS__)
#define MANY(N, T) SIMPLE(N, WAY_LIST, .of = recipe_way_##T)
#define MAP(N, T) SIMPLE(N, WAY_MAP, .of = recipe_way_##T)
#define ROW(N, T, K) SIMPLE(N, WAY_ROW, .of = recipe_way_##T, .n = K)
#define BOX(N, T) SIMPLE(N, WAY_BOX, .of = recipe_way_##T)
#define MAY(N, T) SIMPLE(N, WAY_MAY, .of = recipe_way_##T)
#define OPT(N, T) SIMPLE(N, WAY_OPT, .of = recipe_way_##T, .v = offsetof(N, v))

static SIMPLE(float, WAY_F32)
static SIMPLE(uint8_t, WAY_UINT)
static SIMPLE(uint16_t, WAY_UINT)
static SIMPLE(uint32_t, WAY_UINT)
static SIMPLE(uint64_t, WAY_UINT)
static SIMPLE(int8_t, WAY_INT)
static SIMPLE(size_t, WAY_UINT)
static SIMPLE(bool, WAY_BOOL)
static SIMPLE(Json, WAY_JSON)
static SIMPLE(JsonMap, WAY_JSON_MAP)
SIMPLE(Xf, WAY_XF)
SIMPLE(double, WAY_F64)
SIMPLE(Text, WAY_TEXT)
ROW(D2, double, 2)
ROW(D3, double, 3)
static ROW(V2, float, 2)
static ROW(V3, float, 3)
static ROW(Tri, uint32_t, 3)
static MANY(Reals, double)
static MANY(Floats, float)
static MANY(Ids, uint32_t)
static MANY(D2s, D2)
static MANY(D3s, D3)
static MANY(V2s, V2)
static MANY(V3s, V3)
static MANY(Tris, Tri)
#include "recipe/said.def"
