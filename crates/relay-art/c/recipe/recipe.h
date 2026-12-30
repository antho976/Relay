// What a recipe holds once it was read, in plain C: src/recipe.rs and the types it is made of. The types are in said.def; how one of any
// type is printed, compared and written as JSON is one walk over tables (`Way`), not a function for each.
//
//   Text t = recipe_debug(m, recipe_way_RRecipe(), &recipe);        // word for word what the Rust's {:?} prints
#pragma once
#include "base/vec.h"
#include "file/json.h"
#include "star/star.h"

typedef struct Way Way;
typedef const Way *(*WayOf)(void);
/// How JSON has a thing: its name as it is, in small letters or in small_letters; the kind under "op" beside the parts, or not told at
/// all; one that is only its first part.
enum { AS_IS = 0, LOWER = 1, SNAKE = 2, TAG_OP = 4, UNTAGGED = 8, BARE = 16 };
/// When a part is left out of JSON: never (0), always, when there is nothing in it (none, empty, 0, false), when it is 1.
enum { OUT = 1, ANY = 2, NOT_1 = 3, NEWER = 4 };        // NEWER: as ANY, and {:?} leaves it out too where there is nothing in it: no key of what was said without it is another
typedef enum { WAY_F64, WAY_F32, WAY_UINT, WAY_INT, WAY_BOOL, WAY_TEXT, WAY_JSON, WAY_JSON_MAP, WAY_XF,
    WAY_STRUCT, WAY_FIELDS, WAY_TUPLE, WAY_SPREAD, WAY_WRAP, WAY_ENUM, WAY_WORDS, WAY_LIST, WAY_ROW, WAY_BOX, WAY_MAY, WAY_OPT, WAY_MAP, WAY_LATER, WAY_KEYED, WAY_MADE } WayIs;
typedef struct { const char *name; size_t at; WayOf of; uint32_t how; } WayPart;
struct Way { const char *name; WayIs is; uint32_t how; size_t size, n, v; const WayPart *parts; WayOf of; };   // n: parts, or how long a row is; v: where an OPT has its thing

typedef Json JsonMap;      // an object

// ---- the types' names, and the enums
#define LATER(N, S) typedef struct N { uint8_t none; } N;
#define KEYED(N, S) typedef struct N { uint8_t key[32]; const void *made; } N;
#define MADE(N, S, T) typedef struct N N;
#define WORDS(N, S, H, ...) typedef enum { __VA_ARGS__ } N;
#define ENUM(N, S, H, ...) typedef struct N N; enum { __VA_ARGS__ };
#define LINED ENUM
#define V(I, S, T, M) I,
#define U(I, S) I,
#define STRUCT(N, S, ...) typedef struct N N;
#define FIELDS(N, ...) typedef struct N N;
#define SPREAD(N, ...) typedef struct N N;
#define TUPLE(N, ...) typedef struct N N;
#define WRAP(N, S, ...) typedef struct N N;
#define MANY(N, T)
#define MAP(N, T)
#define ROW(N, T, K)
#define BOX(N, T)
#define MAY(N, T)
#define OPT(N, T)
#include "recipe/said.def"
#undef LATER
#undef KEYED
#undef MADE
#undef WORDS
#undef ENUM
#undef LINED
#undef V
#undef U
#undef STRUCT
#undef FIELDS
#undef SPREAD
#undef TUPLE
#undef WRAP
#undef MANY
#undef MAP
#undef ROW
#undef BOX
#undef MAY
#undef OPT

// ---- the types
#define LATER(N, S)
#define KEYED(N, S)
#define MADE(N, S, T) struct N { const T *of; const void *made; };
#define WORDS(N, S, H, ...)
#define F(T, M, H) T M;
#define V(I, S, T, M) T M;
#define U(I, S)
#define ENUM(N, S, H, ...) struct N { uint32_t is; union { __VA_ARGS__ }; };
#define LINED(N, S, H, ...) struct N { uint32_t is, line; union { __VA_ARGS__ }; };
#define STRUCT(N, S, ...) struct N { __VA_ARGS__ };
#define FIELDS(N, ...) struct N { __VA_ARGS__ };
#define SPREAD(N, ...) struct N { __VA_ARGS__ };
#define TUPLE(N, ...) struct N { __VA_ARGS__ };
#define WRAP(N, S, ...) struct N { __VA_ARGS__ };
#define MANY(N, T) typedef struct { T *p; size_t n, cap; } N;
#define MAP(N, T) typedef struct { T *p; size_t n, cap; } N;
#define ROW(N, T, K) typedef struct { T c[K]; } N;
#define BOX(N, T) typedef T *N;
#define MAY(N, T) typedef T *N;
#define OPT(N, T) typedef struct { bool is; T v; } N;
#include "recipe/said.def"
#undef LATER
#undef KEYED
#undef MADE
#undef WORDS
#undef F
#undef V
#undef U
#undef ENUM
#undef LINED
#undef STRUCT
#undef FIELDS
#undef SPREAD
#undef TUPLE
#undef WRAP
#undef MANY
#undef MAP
#undef ROW
#undef BOX
#undef MAY
#undef OPT

// ---- the tables
#define LATER(N, S) const Way *recipe_way_##N(void);
#define KEYED(N, S) const Way *recipe_way_##N(void);
#define MADE(N, S, T) const Way *recipe_way_##N(void);
#define WORDS(N, S, H, ...) const Way *recipe_way_##N(void);
#define ENUM(N, S, H, ...) const Way *recipe_way_##N(void);
#define LINED ENUM
#define STRUCT(N, S, ...) const Way *recipe_way_##N(void);
#define FIELDS(N, ...) const Way *recipe_way_##N(void);
#define SPREAD(N, ...) const Way *recipe_way_##N(void);
#define TUPLE(N, ...) const Way *recipe_way_##N(void);
#define WRAP(N, S, ...) const Way *recipe_way_##N(void);
#define MANY(N, T) const Way *recipe_way_##N(void);
#define MAP(N, T) const Way *recipe_way_##N(void);
#define ROW(N, T, K) const Way *recipe_way_##N(void);
#define BOX(N, T) const Way *recipe_way_##N(void);
#define MAY(N, T) const Way *recipe_way_##N(void);
#define OPT(N, T) const Way *recipe_way_##N(void);
#include "recipe/said.def"
#undef LATER
#undef KEYED
#undef MADE
#undef WORDS
#undef ENUM
#undef LINED
#undef STRUCT
#undef FIELDS
#undef SPREAD
#undef TUPLE
#undef WRAP
#undef MANY
#undef MAP
#undef ROW
#undef BOX
#undef MAY
#undef OPT
const Way *recipe_way_double(void); const Way *recipe_way_D2(void); const Way *recipe_way_D3(void); const Way *recipe_way_Text(void); const Way *recipe_way_Xf(void);

/// As the Rust's `{:?}` prints it.
void recipe_say(Mem *m, Bytes *to, const Way *w, const void *of);
Text recipe_debug(Mem *m, const Way *w, const void *of);
/// All it says but the lines it was written on, for a key of what is made from it. `recipe_json` is none for a figure: it leaves out what has a key
/// of its own in the Rust (its clips, its skin, what is drawn on it, what hangs on it, its hair).
void recipe_say_whole(Mem *m, Bytes *to, const Way *w, const void *of);
/// The thing again from what `{:?}` printed of it: how a part whose C is not there yet can be answered by the Rust. False: it is no such
/// text, or holds JSON that says something.
bool recipe_read(Mem *m, const Way *w, Text from, void *out);
/// As serde writes it, which is what the keys of the cache are made from.
void recipe_json(JsonOut *to, const Way *w, const void *of);
/// The same of a part, or a texture with its `high` parts, without the lines they were written on.
void recipe_json_unplaced(JsonOut *to, const Way *w, const void *of);
/// Whether two are the same (`==` of the Rust: a NaN is not itself, -0 is 0).
bool recipe_same(const Way *w, const void *a, const void *b);
/// None, empty, 0, false: what `ANY` leaves out.
bool recipe_nothing(const Way *w, const void *of);

static inline Text recipe_words(const char *zero_ended) { return (Text){zero_ended, strlen(zero_ended)}; }
static inline bool recipe_is(Text t, const char *word) { size_t n = strlen(word); return t.n == n && (!n || !memcmp(t.p, word, n)); }
static inline bool recipe_alike(Text a, Text b) { return a.n == b.n && (!a.n || !memcmp(a.p, b.p, a.n)); }

// ---- what a shape is, asked of its description alone (shape.c)
const RGrown *recipe_grown(const RShape *s);                    // world::grown: what it was grown as, however it was moved since
bool recipe_open(const RShape *s);                              // world::open: one may go into it
const char *recipe_leafy(const RShape *s);                      // world::leafy: the ready stuff its leaves are of, or NULL
const RCombed *recipe_combed(const RShape *s);                 // c/comb: what it is, where it is combed hair, moved or copied; or NULL
RLeafageOpt recipe_leafage(const RShape *s);                    // world::leafage
bool recipe_watery(const RShape *s, bool *falls);               // world::watery
const char *recipe_stony(const RShape *s);                      // world::stony, or NULL
bool recipe_eyed(const RAssetRecipe *a, Text mat);             // the painted ball or the clear skin of one of its eyes
bool recipe_shines(const RShape *s);                            // world::shines
/// Of a land's roads: what each part of their model is of, by its number, and the ready cover it has when nobody says (NULL: it is no road).
enum { ROAD_PARTS = 15 };
extern const char *const recipe_road_parts[ROAD_PARTS];
const char *recipe_paved(const RShape *s);
bool recipe_large(const RShape *s);                             // world::large
double recipe_shade(const RShape *s);                           // world::shade
RUv recipe_uv(const RShape *s);                                 // model::uv_of
bool recipe_is_fine(const RShape *s);                           // sculpt::is_fine
const RAdopt *recipe_adopt(const RShape *s);                    // a model taken in from outside, moved or not; NULL
void recipe_adopted(Mem *m, const RShape *s, RTexts *out);      // the files of all such in it, each once
RU32Opt recipe_usual(const RShape *s);                         // how many triangles a stone wants which nobody asked a number of
bool recipe_said(const RShape *s);                              // sculpt::said
bool recipe_fine(const RShape *s, RU32Opt *tris);               // sculpt::fine, whether there is one and its triangles
RShape recipe_shared(Mem *m, const RShape *s, uint32_t by);     // sculpt::shared, as a new shape
/// The same shape with what `by` answers for each model of `solid.file()` in it; not of one that a `.fewer()` thins which is not its last step, nor
/// under what is sculpted where `sculpted` is not said. `top`: true of a whole part.
typedef RShape (*RecipeRefile)(void *of, const RSolidFile *f, const RShape *as);
RShape recipe_refiled(Mem *m, const RShape *s, bool top, bool sculpted, RecipeRefile by, void *of);
/// A file's path, and what more is asked of it: one that is to fall as cloth first is called `w/sack.npz settled {..}` everywhere, for no other is the same.
Text recipe_file_path(Text name);
Text recipe_file_asked(Text name);                              // the object in brackets, or none
bool recipe_filed(const RShape *s);                             // whether there is a model of `solid.file()` in it
const RShape *recipe_under(const RShape *s);                    // what its last step was done to, where that is one thing; NULL
const char *recipe_shape_name(const RShape *s);                 // Shape::name

// ---- the keys of what is kept (key.c)
typedef struct { uint8_t c[32]; } RecipeKey;
typedef struct { Text path; RecipeKey key; } RecipeFile;        // a file that was read, and the hash of what was in it
/// Every file a shape is made from, each once, in the Rust's order.
void recipe_files(Mem *m, const RShape *s, RTexts *out);
/// cache::part_key: everything the part's mesh hangs on, not its line. `slot`, `slots`: the two numbers of its slot.
RecipeKey recipe_part_key(Mem *m, Text asset, uint32_t index, uint32_t slot, uint32_t slots, const RPart *part, const RecipeFile *files, size_t n);
Text recipe_texture_text(Mem *m, const RTexture *t);             // cache::texture_text
/// Whether some paint in it comes out of a file, tex.adopted or tex.own: its key is then that of the files too.
bool recipe_texture_reads(Mem *m, const RTexture *t);
RecipeKey recipe_asset_key(Mem *m, const RAssetRecipe *a, const RecipeKey *parts, size_t n);
