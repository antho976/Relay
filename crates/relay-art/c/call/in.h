// What the files of c/call share. A mistake stays told (star_fail keeps the first), so a call reads all it takes, one after another in
// the order of the Rust's, and asks once whether any was wrong, before it does anything with them.
#pragma once
#include "live/live.h"
#include "call/call.h"

#define COUNT(list) (sizeof(list) / sizeof *(list))
/// A function a recipe calls: `a` is {what was given by place, what by name}.
#define CALL_ARGS Star *s, Val self, const Val *a, const Native *of
#define CALL(name) static Val name(CALL_ARGS)
#define UNUSED_ (void)self, (void)a, (void)of
/// Its options, in order, the first `required` of which must be there, read from `a` into the Bound `b`.
#define OPTIONS(b, called, required, ...) static const char *const b##_names[] = {__VA_ARGS__}; BOUND(b); if (!star_bind(s, &b, called, b##_names, COUNT(b##_names), required, a[0], a[1])) return WRONG_
#define WRONG_ ((Val){.kind = V_WRONG})
#define STOP(...) return star_fail(s, __VA_ARGS__)
#define BAD star_failed(s)

static inline CallStore *store(Star *s) { return star_of(s); }
static inline RSpan here(Star *s) { RSpan o = {.file = store(s)->file, .by = star_led(s)}; star_here(s, &o.line, &o.col); return o; }
#define NEW(T, ...) ({ T *new_ = star_room(s, sizeof *new_); *new_ = (__VA_ARGS__); new_; })
#define ADD(list, ...) PUSH(store(s)->m, list, __VA_ARGS__)
#define LONG(list, n) SIZED(store(s)->m, list, n)

// ---- one value
/// Whether it is a number: `num(v, ..).is_ok()`.
static inline bool numeric(Val v) { return v.kind == V_BOOL || (v.kind == V_INT && v.i >= INT32_MIN && v.i <= INT32_MAX) || (v.kind == V_NUM && v.d == v.d); }
static inline double num(Star *s, Val v, const char *what) { double x = 0.; star_a_num(s, v, what, &x); return x; }
static inline D3 vec3(Star *s, Val v, const char *what) { D3 o = {0}; star_a_vec(s, v, what, o.c, 3); return o; }
static inline D2 vec2(Star *s, Val v, const char *what) { D2 o = {0}; star_a_vec(s, v, what, o.c, 2); return o; }
/// Whether it can be read as so many numbers; no mistake where it cannot.
bool call_tried(Star *s, Val v, double *out, size_t n);
D2s call_points2(Star *s, Val v, const char *what);
D3s call_points3(Star *s, Val v, const char *what);
static inline Text said(Val v) { return v.kind == V_TEXT ? (Text){v.text->p, v.text->n} : (Text){0}; }
static inline bool is_text(Val v) { return v.kind == V_TEXT; }
static inline Text show(Star *s, const Way *w, const void *of) { return recipe_debug(store(s)->m, w, of); }     // {:?}, for a mistake

/// Degrees, told where they are radians: a twelfth of pi is no angle anybody means in degrees.
double call_turned(Star *s, double v, const char *what);

// ---- one option: what was given, or what is said here
/// "solid.box() `size`"
const char *call_what(Bound *b, const char *n);
static inline Val got(Bound *b, const char *n) { return star_in_bound(b, n); }
static inline bool has(Bound *b, const char *n) { return given(star_in_bound(b, n)); }
// sane.c: what an option's own name says of what stands there. False in BAD afterwards.
void call_sane(Bound *b, const char *n, double v), call_no_text(Bound *b, const char *n);
bool call_no_prop(Star *s, const char *fname, const char *takes, Text key);   // sane.c: whether what is said of a thing put down is no prop of the game but an option misspelt; it is told then
double call_plain(double v);                                    // sane.c: as somebody writes it: .15, where .05 * 3 is .15000000000000002
double call_radians(double v);                                  // the degrees that these radians are; 0: they are no angle that people write
static inline double real(Bound *b, const char *n, double or) { if (has(b, n)) { bound_num(b->s, b, n, &or); call_sane(b, n, or); } return or; }
/// One with a least and a most, told where what was given is past them: held to them without a word, it was taken for what had been said.
static inline double real_from(Bound *b, const char *n, double or, double lo, double hi) {
    const bool is = has(b, n);
    or = real(b, n, or);
    if (is && !star_failed(b->s) && !(or >= lo - 1e-9 && or <= hi + 1e-9)) star_fail(b->s, "%s is from %g to %g, not %g", call_what(b, n), lo, hi, or);
    return within(or, lo, hi);
}
static inline double real_above(Bound *b, const char *n, double or, double lo) {
    const bool is = has(b, n);
    or = real(b, n, or);
    if (is && !star_failed(b->s) && !(or >= lo - 1e-9)) star_fail(b->s, "%s is %g or more, not %g", call_what(b, n), lo, or);
    return most(or, lo);
}
static inline uint32_t count(Bound *b, const char *n, uint32_t or, uint32_t least_) { bound_count(b->s, b, n, least_, &or); return or; }
/// How many come of a sum. One that is no number (endless less endless, nothing by nothing) is the least: C says nothing of what whole number it would be.
static inline uint32_t call_whole(double x, double least_, double most_) { return x > least_ ? (uint32_t)(x < most_ ? x : most_) : (uint32_t)least_; }
/// One that goes both ways, so that there are as many triangles as its square: `most_` of them are finer than is seen. 1000 for the edge of a box took 9 GB.
static inline uint32_t count_both(Bound *b, const char *n, uint32_t or, uint32_t least_, uint32_t most_) { or = count(b, n, or, least_); return or > most_ ? most_ : or; }
static inline bool flag(Bound *b, const char *n, bool or) { bound_bool(b->s, b, n, &or); return or; }
static inline Text text(Bound *b, const char *n, const char *or) { Text t = recipe_words(or); if (has(b, n)) { bound_text(b->s, b, n, &t); if (!t.n) call_no_text(b, n); } return t; }
static inline D3 three(Bound *b, const char *n, D3 or) { bound_nums(b->s, b, n, or.c, 3); if (!strcmp(n, "rot") && !star_failed(b->s)) for (int k = 0; k < 3; k++) call_turned(b->s, or.c[k], call_what(b, n)); return or; }
RRealOpt call_own_sharp(Bound *b);                              // `sharp=` of one part
static inline RRealOpt maybe(Bound *b, const char *n) { return has(b, n) ? (RRealOpt){true, real(b, n, 0.)} : (RRealOpt){0}; }
static inline RTextOpt maybe_text(Bound *b, const char *n) { return has(b, n) ? (RTextOpt){true, text(b, n, "")} : (RTextOpt){0}; }
Ids call_ints(Bound *b, const char *n);
/// `at` and `rot`, or a given `m`, as one.
Xf call_place(Bound *b);
D3 call_turned3(Star *s, D3 v, const char *what);
/// "x", "y" or "z".
uint8_t call_axis(Bound *b, const char *n, const char *or);
/// "solid.box() `size`"
const char *call_say(Star *s, const char *how, ...) __attribute__((format(printf, 2, 3)));
static inline bool among(double x, double lo, double hi) { return x >= lo && x <= hi; }        // no NaN is

// ---- the things a recipe holds
typedef struct { size_t index; Text name; } Handle;           // of an Asset, a sim or a figure: its place in the recipe
extern const HostType call_FIGURE, call_ASSET, call_XF, call_RNG, call_SOLID, call_SHATTER, call_SIM;
static inline void *held(Val v, const HostType *t) { return v.kind == V_HOST && (v.host->type == t || v.host->type->as == t) ? v.host->of : NULL; }
RAssetRecipe *call_asset(Star *s, Val self);
bool call_add_part(Star *s, Val self, Bound *b, RShape shape, Text mat, Xf xf, RUv usual);
Text call_named(Star *s, Val v, const char *what);            // an asset by its handle or its name
RSpot call_spot(Star *s, Val v, const char *what);
Json call_json(Star *s, Val v);                               // as serde has it; false in BAD where it cannot be
uint64_t call_seed(Text t);                                   // `seed_of`: FNV-1a
D3s call_bend(Star *s, const D3s *p, double bend);            // `bend_path`

bool call_taken(Star *s, Text name);                            // whether a figure or an asset is called that already
bool call_no_name(Text name);                                 // no name for a file

// ---- guise.c: another look than real
Val call_do_look(CALL_ARGS);
void call_guised(Star *s);
bool call_guise_locks(Star *s);

// ---- shapes, which several calls read the same way
RShape call_sheet(Bound *b), call_lathe(Bound *b), call_tube(Bound *b), call_loft(Bound *b);
RShape call_shape(Star *s, Val v, const char *what);
Val call_solid(Star *s, RShape shape);
bool call_bearable(Star *s, const Way *w, const void *of);                 // weigh.c: whether a shape or a field is not too deep or too much to walk through. False: told
static inline RShape solid_of(Star *s, RSolid one) { one.line = here(s).line; return (RShape){.is = SHAPE_SOLID, .solid = NEW(RSolid, one)}; }
#define STEP(kind, field, ...) call_solid(s, solid_of(s, (RSolid){.is = kind, .field = {__VA_ARGS__}}))
Val call_set(Star *s, RShape shape, Bound *b);                // where `at` and `rot` put it

D2s call_rr(Star *s, double w, double h, double r, uint32_t seg, double cx, double cy);     // `rr_points`
int call_added(Star *s, Val self, const Val *a);              // what `add` was given is a kit, whose parts it puts there itself: 1; -1: told; 0: it is none
RTexture *call_texture(Star *s, const Val *a);                // star_tex `texture_of`. NULL: told
bool call_stuff(Star *s, const Val *a, RStuff *out);          // star_tex `stuff_of`

/// place.c: an asset or a list of them; and what is near by, each within so many metres: `"SM_Door"`, a list, `(door, 2)`, `{door: 2}`.
RTexts call_assets(Bound *b, const char *name);
RTextReals call_reaches(Bound *b, const char *name, double usual);
/// decal.c: `tex.decal`, and `put()` of what it made. `a`: put()'s own.
Val call_decal(CALL_ARGS);
bool call_is_decal(Star *s, Val sheet);
Val call_marked(Star *s, const Val *a);

// ---- fields and models, asked for by more than one file
extern const HostType call_FIELD;
RField call_share_field(Star *s, Val v, const char *what);    // the same of what is 0 to 1
RField call_field(Star *s, Val v, const char *what);          // star_tex `field`: a number, or tex.*
RField call_on_skin(Star *s, Val v, const char *what);        // one that asks nothing of a picture
void call_in_metres(Star *s, const RField *f, const char *what);   // told where it goes from 0 to 1, a metre high, over what is narrower than that
/// The coats again with every field in them changed where it stands for itself: what is made of others is made again of theirs.
RLayers call_layers_with(Star *s, const RLayers *l, RField (*change)(Star *s, const RField *f, const void *by), const void *by);
RLayers call_layers(Star *s, Val v, const char *what);        // star_tex `layers`: a layer, a material, a name or a list of them
D3 call_color(Star *s, Val v, const char *what);              // `color`, in linear light
RD2sList call_stamp_shape(Star *s, Text n, const char *who, const char *more);    // star_tex `shape`; what is wrong is told of `who`, and `more` after it
RDesign call_design(Bound *b, RDesign usual);                // star_tex `design`
RLines call_lines(Star *s, Val v, const char *what);          // `lines`
/// `seen="photo:1"`: places are pixels of that photograph, laid on what its camera shows there; `both`: and in a mirror across this axis, from 1.
typedef struct { bool is; RClay eye; uint8_t both; } CallLens;
CallLens call_lens(Bound *b);
RLineOn call_through(const CallLens *l, D2 px);
RLines call_lines_seen(Star *s, Val v, const char *what, const CallLens *l);      // the lines, and with `both` those in the mirror after them
RLineOn call_mirrored(RLineOn o, uint8_t both);
Val call_new_field(Star *s, RField f), call_new_layers(Star *s, RLayers l);
// brush.c: tex.strokes, tex.paint, tex.between, tex.cause, a material's .where(); and what is told of masks that are alike everywhere
Val call_strokes(CALL_ARGS), call_paint(CALL_ARGS), call_between(CALL_ARGS), call_cause(CALL_ARGS), call_where(CALL_ARGS);
void call_same_everywhere(Star *s, const RTexture *t);
Val call_new_paint(Star *s, RPaint p);                        // what tex.ramp gives
const RPaint *call_paint_held(Val v);                         // NULL: it is none
Val call_marks(CALL_ARGS), call_punch(CALL_ARGS), call_seen(CALL_ARGS), call_own(CALL_ARGS);          // marks.c: tex.marks, tex.punch, tex.seen; own.c: tex.own
bool call_hex(Text t, D3 *out);                               // mats `hex`
Text call_one_of(Bound *b, const char *n, const char *or, const char *const *all, size_t many);      // star_model `one_of`
static inline Val call_model(Star *s, ROp op) { return BAD ? WRONG_ : call_solid(s, solid_of(s, (RSolid){.is = SOLID_MODEL, .model = NEW(ROp, op)})); }
double call_share(Bound *b, const char *n, double usual);     // from 0 to 1
uint32_t call_seeded(Bound *b);
bool call_reads(Star *s, Text path);
bool call_reads_table(Star *s, Text path);
bool call_reads_picture(Star *s, Text path);
Text call_listed(Star *s, const char *const *p, size_t n);    // "a, b, c"

// ---- the photographs whose cameras match found (clay.c)
const Json *call_photo(Star *s, Text name);                   // what is kept of one. NULL: told
void call_photo_eye(Star *s, const Json *j, RClay *c);        // `c` seen by its camera: `ways` right, up, back, from and {f}, `at` the picture's middle and how far off; told where it has none

double call_above(Bound *b, const char *n, double usual);     // a number above zero
RRealOpt call_maybe(Bound *b, const char *n);                 // the same, or none
D3s call_line(Star *s, Val v, const char *what);              // star_model `line`
RShapes call_some(Star *s, Val v, const char *what);          // a solid, or a list of them
RSide call_side(Bound *b, const char *usual);                 // `side`: "top", "x" .. or a way
D2 call_pair(Star *s, Val v, const char *what);               // one number for both, or two
static inline RShape lathe_of(Star *s, const D2 *p, size_t n, uint32_t seg) { RShapeLathe o = {.seg = seg}; for (size_t i = 0; i < n; i++) ADD(o.prof, p[i]); return (RShape){.is = SHAPE_LATHE, .lathe = o}; }

// ---- what is of more than one stuff: solids, each with the name of its material (star_world `KitValue`)
typedef struct { CallParts parts; RTextOpt plumb; struct CallApart *apart; } CallKit;           // apart: open.c, once a piece of it was asked for; `plumb`: what it is called on a body it hangs from, plumb and free to turn
extern const HostType call_KIT;
Val call_kit(Star *s, CallKit k);
Val call_kit_take(CALL_ARGS), call_kit_put(CALL_ARGS), call_kit_change(CALL_ARGS), call_kit_pieces(CALL_ARGS);          // open.c
Val call_ground(CALL_ARGS);                                 // trodden.c: world.ground()
Text call_kit_names(Star *s, const CallKit *k);               // of what it is, for a mistake
const Text *call_kit_named(Star *s, const CallKit *k, Val mats);      // what each part is of, `mats` asked. NULL: told
int call_piece_added(Star *s, Val self, Val first, const Val *a);   // star_room `added`

// ---- what is built and put down with one call (room.c), and goods (goods.c)
/// One asset of it, where it stands in the whole.
typedef struct { Text mesh; Xf xf; const char *kind; Json props; } CallStood;
typedef struct { CallStood *p; size_t n, cap; } CallSet;
Text call_built_name(Bound *b);                                // "Table" is SM_Table
Val call_built(Bound *b, const Val *a, size_t nth, CallSet made);     // put down where its `at`, the nth by place, says, and handed back
const D3 *call_piece_bare(Star *s, Text name, Val v, uint32_t size, GoodsTops *tops, CallSet *made);
int call_goods_added(Star *s, Val self, Val first, const Val *a);
bool call_goods_built(Bound *b, Text name, Val v, CallSet *made);     // false: it is none
Val call_ware(CALL_ARGS), call_stock(CALL_ARGS);
RLayers call_adopted(Star *s, const RTexts *files);             // the look of models taken in from outside
RTexture *call_texture_usual(Star *s, RSpan span);              // a.texture() with nothing said
Val call_coated(CALL_ARGS), call_margin(CALL_ARGS), call_runs(CALL_ARGS), call_round(CALL_ARGS);                   // coat.c: tex.coat, tex.margin, tex.runs, tex.round
RLineOns call_places(Star *s, Val v, const char *what);         // (x, y, z), six numbers as tex.round has them, or a list of either
RField call_on_paint(Star *s, Val v, const char *what);         // a field that is asked before the heights are painted: not tex.raised, not tex.sunk
RLayers call_ready(Star *s, Text name, const CallLook *look);   // a ready material by its name. BAD: there is none
bool call_layers_named(Star *s, Text name);                     // whether a word is a ready material's
D3 call_color_of(const char *hex);
Val call_mat(Star *s, RLayers l);                              // a material of these coats
/// One more solid of a material: beside what is of that one already. `call_joined` makes one solid of each lot.
typedef struct { Text name; RShapes of; } CallLot;
typedef struct { CallLot *p; size_t n, cap; } CallLots;
void call_lot(Star *s, CallLots *all, Text name, RShape shape);
CallKit call_joined(Star *s, const CallLots *all);

bool call_settled(Star *s, CallWrong *wrong);                  // settle.c
bool call_bones_there(Star *s, CallWrong *wrong);             // advice.c: no body is asked for a bone it surely has not

// ---- what each file gives a recipe
/// Methods of a solid that model.c has; solid.c's table holds them all.
Val call_on_array(CALL_ARGS), call_on_add(CALL_ARGS), call_on_around(CALL_ARGS), call_on_along(CALL_ARGS), call_on_scatter(CALL_ARGS), call_on_rivets(CALL_ARGS), call_on_lattice(CALL_ARGS),
    call_on_follow(CALL_ARGS), call_on_wrap(CALL_ARGS), call_on_inset(CALL_ARGS), call_on_extrude(CALL_ARGS), call_on_grooves(CALL_ARGS), call_on_greeble(CALL_ARGS), call_on_blend(CALL_ARGS),
    call_on_offset(CALL_ARGS), call_on_remesh(CALL_ARGS), call_on_mend(CALL_ARGS), call_on_fit(CALL_ARGS), call_on_trim(CALL_ARGS), call_on_bounds(CALL_ARGS), call_on_on(CALL_ARGS);
extern const Native call_BODIES[]; extern const size_t call_N_BODIES;           // body.c
/// Clay (clay.c): `solid.clay()`, and what is done to a solid as to clay.
Val call_clay(CALL_ARGS), call_on_ball(CALL_ARGS), call_on_limb(CALL_ARGS), call_on_flap(CALL_ARGS), call_on_meld(CALL_ARGS), call_on_draw(CALL_ARGS), call_on_strokes(CALL_ARGS), call_on_tufts(CALL_ARGS), call_on_soften(CALL_ARGS), call_on_pull(CALL_ARGS), call_on_swell(CALL_ARGS);
Val call_on_edit(CALL_ARGS);                                  // edit.c: `s.edit()`, its faces, edges and points
/// A sculptor's brushes (brushes.c); places as the clay under a solid has them (clay.c), and one more thing sculpted (solid.c).
Val call_on_sculpt(CALL_ARGS);
RClay call_clay_eye(const RShape *of);                        // how that clay is seen, without its steps; of none: metres
bool call_clay_spot(Star *s, const RClay *c, Val v, const char *what, D3 *at, bool *flat), call_clay_mirror(Bound *b, const RClay *c, D3 *at, D3 *n);
double call_clay_wide(const RClay *c, D3 at);                 // how many metres one of its numbers is there
Val call_sculpted(Star *s, Val self, const RStep *more, size_t n);
/// What clay goes on from (form.c), and where a named place of it is.
Val call_form(CALL_ARGS), call_on_place(CALL_ARGS), call_on_set(CALL_ARGS);
Val call_pictures(CALL_ARGS), call_on_over(CALL_ARGS);         // hewn.c, clay.c
bool call_hewn_eye(Star *s, const RShape *of, Text name, RClay *c);      // `c` seen by the camera of one of the pictures a solid was made from. False: told
/// The part of a form a solid is, made to be set into something; NULL: it is none.
const RForm *call_part_of(const RShape *o);
extern const Native call_MODELS[], call_PATHS[], call_TEXS[], call_ASSETS[], call_SOLIDS[], call_ALONES[], call_ON_SOLID[], call_PHYSICS[], call_WORLDS[], call_PLACES[], call_ROOMS[], call_FORGES[], call_FORGED[], forged_ARMS[], call_CARRIED[], call_START_FIGURE;
extern const Native comb_CALLS[]; extern const size_t comb_N_CALLS; Val comb_on_solid(CALL_ARGS);       // c/comb/said.c
extern const Native call_CAVES[]; extern const size_t call_N_CAVES;             // cave.c
extern const size_t call_N_MODELS, call_N_PATHS, call_N_TEXS, call_N_ASSETS, call_N_SOLIDS, call_N_ALONES, call_N_ON_SOLID, call_N_PHYSICS, call_N_WORLDS, call_N_PLACES, call_N_ROOMS, call_N_FORGES, call_N_FORGED, forged_N_ARMS, call_N_CARRIED;
RShape call_grown(Star *s, const RGrownKind *what, uint32_t part, uint32_t level);      // world.c: part of what a generator makes, 0 close to
Val call_globe(CALL_ARGS);                                      // globe.c: `a.eye()`
Val call_stages(CALL_ARGS);                                     // stages.c: `a.stages()`
Val snug_pieces(CALL_ARGS);                                                   // c/kit/calls.c
Val call_later(Star *s, const char *name);
/// `attr` of a kind: a call the Rust has on it and the C has not yet.
Val call_missing(Star *s, const char *kind, Text name);
Val call_missing_on_solid(Star *s, Val v, Text name);
extern const Param call_OPTIONS[2];                           // *args, **kwargs
#define TAKES(name, fn) {name, fn, call_OPTIONS, 2, NULL, NULL}

extern const Native call_FARS[]; extern const size_t call_N_FARS; void call_far_settled(Star *s);        // far.c

extern const char *const call_VEHICLE[8];                                   // the words of f.vehicle(); forge.vehicle() has all but the last
void call_vehicle(Bound *b, RVehicleSpec *out);                             // src/star_vehicle.rs `spec`, in room.c. What is wrong is told
