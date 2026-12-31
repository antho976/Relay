// What a recipe can call, in plain C: src/starlib.rs, src/star_physics.rs, src/star_solid.rs and the others of src/star_*.rs, and
// `eval` of src/lib.rs, which runs a recipe into what it said (recipe/recipe.h). No geometry is made here: a call reads what it is
// given, says in words what is wrong with it, and writes down the rest.
//
//   CallStore said; CallWrong wrong;                                    // the file's name is in `rules`
//   if (!call_eval(&mem, &rules, text, n, &help, &said, &wrong)) .. wrong.at.line, wrong.message ..; else said.recipe
//
// What a call asks of parts whose C is made elsewhere is handed in (`CallHelp`); one that is NULL ends the recipe with CALL_LATER and the call's
// name. Only tests of a part by itself leave one out: make/help.c and place/help.c have them all, so the whole program never says it.
#pragma once
#include "goods/tops.h"
#include "recipe/recipe.h"

#define CALL_LATER "not in C yet: "
typedef struct { RSpan at; Text message; RTextOpt fix; } CallWrong;

/// An outline and the holes in it.
typedef struct { D2s outer; RD2sList holes; } CallRegion;
typedef struct { CallRegion *p; size_t n, cap; } CallRegions;

/// What a ready material may be told: `Look` of src/tex/mats.rs.
typedef struct { RTextOpt kind; RD3Opt color; double wear, dirt, age; RRealOpt moss; double damp; RRealOpt rough; double scale; uint32_t seed; RRealOpt rust; double heat; RRealOpt boards; Text weave, under; } CallLook;
extern const CallLook call_LOOK;                                     // when nothing is said

/// How a piece of a room is painted: `Looks` of src/world/room/paint.rs.
typedef struct { Text style; RD3Opt color, cloth, glow; double age; uint32_t seed; D2 half; Text kind; } CallLooks;
/// What a piece of a room is made of (`room::split`, `room::mats`, `soft::covers`): each part's number, its stuff and what moves it (-1: it stands
/// still), all that moves, and the shapes that are laid on it. `lo`, `hi`: the corners of all of it, or of one thing that moves.
typedef struct { uint16_t part; Text stuff; int32_t mover; } CallRoomPart;
typedef struct { CallRoomPart *p; size_t n, cap; } CallRoomParts;
typedef struct { Text name; D3 at, axis; bool slides; double most; D3 lo, hi; } CallMover;
typedef struct { CallMover *p; size_t n, cap; } CallMovers;
typedef struct { Text name; RShape shape; } CallPart;
typedef struct { CallPart *p; size_t n, cap; } CallParts;
typedef struct { CallRoomParts parts, mats; CallMovers movers; CallParts covers; D3 lo, hi; } CallRoom;
typedef struct { RShapes on; D3s through; D3 way; bool sided, closed; double wide, gap, step; } CallTaut;       // path.taut, as drape_taut has it
/// A whole room (`plan::whole`): its pieces, how large the pictures of each and all the places it stands at: x, y, z and its yaw; and its renders.
typedef struct { Text name; RRoomPiece piece; CallLooks looks; RReal4s at; uint32_t size; } CallItem;
typedef struct { CallItem *p; size_t n, cap; } CallItems;
/// A cave (`cavern_plan`): how many pieces it is cut into and which parts each has (a bit each), where its lamps hang and which way they face, whether
/// water stands in it, and how one gets on in it: the least height and width and the steepest stretch (degrees), where; the ends that lead nowhere.
typedef struct { Ids parts; D3s seats, lamps, ways; bool water; double high, wide, steep, length, drop; D3 low, narrow, steepest; D3s ends; } CallCavern;
typedef struct { Text name, ask; } CallAsk;                          // ask: JSON
typedef struct { CallAsk *p; size_t n, cap; } CallAsks;
typedef struct { CallItems items; CallAsks renders; } CallWhole;

/// A face, an edge or a point of a solid that is edited, as `e.list()` hands it back (c/edit, EditSeen), and what a choice of them comes to: `kind` 0 faces,
/// 1 edges, 2 points; `places`: the middle of all of it, or of every piece, z out of it.
typedef struct { uint32_t id; D3 at, way; double size; uint32_t n; } CallSeen;
typedef struct { CallSeen *p; size_t n, cap; } CallSeens;
typedef struct { uint32_t kind; CallSeens seen; struct { Xf *p; size_t n, cap; } places; } CallChosen;

/// Worked out elsewhere, for the call that asks: each tells its mistake with star_fail and is false then.
typedef struct {
    bool (*render)(Star *s, Text ask);                              // render/ask.rs `Ask::read` of render/stand.rs `as_if` of this JSON
    bool (*text)(Star *s, Text text, double size, Text font, double spacing, double align, double wide, CallRegions *out);   // model/text.rs `text`
    bool (*svg)(Star *s, Text d, RRealOpt size, RD2sList *out);     // `svg`
    bool (*regions)(Star *s, RD2sList loops, CallRegions *out);     // `regions`
    bool (*bounds)(Star *s, const RShape *of, D3 corners[2]);       // shapes.rs `shape_mesh`, and `bounds` of that
    bool (*shells)(Star *s, const RShape *of, D3s *lo, D3s *hi);    // open/still.c: two corners of each piece that hangs together, the largest first
    bool (*taut)(Star *s, const CallTaut *of, D3s *out);            // path.taut: a line drawn tight over solids
    bool (*on)(Star *s, const RShape *of, D3 from, D3 way, Xf *out);        // where a ray meets it: z out of its skin there, y as far up as it goes
    bool (*paint)(Star *s, Text name, const CallLook *look, RLayers *out);      // tex/words.rs `paint`. False: there is none
    bool (*stuff)(Star *s, Text name, RStuff *out);                 // `stuff`. False: there is none
    void (*years)(Star *s, const CallLook *look, RLayers *out);     // tex/mats.rs `years`
    bool (*effect)(Star *s, Text ask, Text name);                   // fx `FxAsk::read`
    void (*burnt)(Star *s, uint32_t seed, RLayers *out);            // tex/mats.rs `burnt`
    void (*room)(Star *s, const RRoomPiece *of, CallRoom *out);
    bool (*room_stuff)(Star *s, Text name, const CallLooks *looks, RStuff *out);   // room/paint.rs `stuff`, `coats` and `sheen`. False: there is none
    bool (*room_coats)(Star *s, Text name, const CallLooks *looks, RLayers *out);
    bool (*room_sheen)(Star *s, Text name, RStuff *out);
    void (*room_whole)(Star *s, Text kind, D2 size, uint64_t seed, CallWhole *out);
    void (*vehicle)(Star *s, const RVehicleSpec *of, CallRoomParts *out);           // vehicle `built`: the parts that have triangles, their stuffs by `coat::name`
    // Whole calls of parts above this one (star_cover.rs):
    Fn tex_over, tex_water, tex_cover;
    void (*cavern)(Star *s, const RCave *of, CallCavern *out);       // cave/help.c: what comes of a cave as it is said
    uint32_t (*crypt)(Text what);                                   // which parts a dungeon's piece has, a bit each
    bool (*sky)(Star *s, const Json *ask);                          // render/sky.rs `SkyAsk::read`
    // What is settled once a recipe has run:
    void (*grow)(Star *s);                                          // place/near.rs `grow`: what a place has by itself
    bool (*ready)(Star *s, Text kind, RStuff *out);                 // tex/stuff.rs `Stuff::like`. False: there is none
    void (*cover)(Star *s, Text name, Text like, RSpan span);       // star_cover.rs `plain`
    void (*covered)(Star *s);                                       // `unlaid` and `snow`
    bool (*sounds)(Text name, D3 *out);                             // the colour a material has by its name alone; false: it says none
    void (*vehicles)(Star *s);                                      // vehicle/coat.rs `settle` of the store's recipe and stuffs
    void (*water)(Star *s, const RWater *told, Text name, bool falls, RSpan span);      // tex/water.rs `settle` of `told`, or of its `plain` where that is NULL
    bool (*made)(Star *s, RSpan *at, Text *why);                    // tex/stuff.rs `settle`: every asset gets what it is made of. False: `at` and `why`
    bool (*chosen)(Star *s, const RShape *of, const REditChoice *what, bool each, CallChosen *out);       // of a solid that is edited (c/edit): `places` where `what` is each piece by itself or not
    bool (*tops)(Star *s, const RShapes *of, GoodsTops *out);       // goods/tops.h, of all of them together. False: told
    Text photos;                                                    // art.photos.json of the worktree, which solid.clay(seen="photo:..") reads (c/photo writes it); none: there is no such file
    Text look;                                                      // `look(..)` written out, as [look] of the worktree's art.toml has it (look/guise.h); none: there is no such
    unsigned threads;                                               // that a call may share its work over; 0: one
    bool (*picture)(Star *s, const char *path, Bytes *out, const char **why);      // a file of the worktree `root`, for a call that looks into it while the recipe runs
    const char *root;                                               // NULL: there is none
} CallHelp;

/// The most copies one place holds.
enum { CALL_PLACE_MOST = 3000000 };
/// Of the eye of a place (src/place/mod.rs, `Eye`): degrees it looks to the right of +Y, and the place on the map that is `x` of the way across
/// the picture, `far` metres off.
double call_eye_ahead(const RPlaceEye *e);
D2 call_eye_across(const RPlaceEye *e, double x, double far);

/// What a recipe has said by the time its last line ran.
/// What take() gave of a figure: which one, and before which of its steps.
typedef struct { ROpenTaken is; size_t figure; uint32_t from; } CallOpened;
typedef struct { CallOpened *p; size_t n, cap; } CallOpeneds;
typedef struct { Mem *m; Text file; RRecipe recipe; RStuffs stuffs; const CallHelp *help; Star *run; const struct HeadLore *lore; RTexts marks; struct CallWeighed *weighed; size_t n_weighed, room_weighed; struct StarBook *goods; uint64_t id; CallOpeneds opened; } CallStore;      // lore: what every head is made of, once tex.body(); id: no other run has it; marks: names clay was marked with has asked
/// The run a recipe is of: `r` is that run's own, no copy.
static inline const CallStore *call_store_of(const RRecipe *r) { return (const CallStore *)((const char *)r - offsetof(CallStore, recipe)); }

/// Runs a recipe's text and keeps what it said, not settled yet. False: `wrong` says why, and `said` holds what came before.
bool call_run(Mem *m, const StarRules *rules, const char *text, size_t n, const CallHelp *help, CallStore *said, CallWrong *wrong);

/// What the whole of it settles (src/lib.rs `eval`, after the run): what every material is of that nobody said, and what is odd. Once, on what
/// call_run gave, while its `Mem` is open. What needs a figure that wears something, or a place, which no call makes yet, is not in it.
bool call_settle(CallStore *said, CallWrong *wrong);
/// Both: `eval` of src/lib.rs.
bool call_eval(Mem *m, const StarRules *rules, const char *text, size_t n, const CallHelp *help, CallStore *said, CallWrong *wrong);

/// For who answers a call of CallHelp in the words of `{:?}`.
bool call_read(Star *s, const Way *w, Text from, void *out);
Text call_json_text(Mem *m, const Way *w, const void *of);          // as serde has it
bool call_known_there(const RField *f);                              // whether it can be asked of places that are no pixels yet

// ---- the names there are (words.c): what a recipe may call, and what to write instead of what is not there
typedef struct { const char *name; const char *const *of; size_t n; } CallNames;
extern const CallNames call_SPACES[], call_KINDS[]; extern const size_t call_N_SPACES, call_N_KINDS;
extern const CallNames call_ALONE;
const char *call_unnamed(void);                                     // a call there is that stands in no list, so that no recipe finds it; NULL: none
/// The words there are for things: every paint, fine tile, weave, mark of a tool, and what ornament is made of.
extern const CallNames call_PAINTS, call_GRAINS, call_WEAVES, call_MARKS, call_BANDS, call_FILLS, call_ROUNDS, call_FAMILIES;
extern const CallNames call_SORTS[]; extern const size_t call_N_SORTS;                   // the kinds a material has: mats::KINDS
extern const char *const call_COLORS[][2]; extern const size_t call_N_COLORS;            // render/material.rs
/// `words::instead` and `words::python`: a fix, and what to add to the message.
typedef struct { RTextOpt fix; Text there; } CallInstead;
CallInstead call_instead(Star *s, Text message);
RTextOpt call_python(Star *s, Text source, uint32_t line, uint32_t col);
/// advice.c: a better fix than the nearest name for what was told; and, where nothing better is known, the call written whole.
bool call_advised(Star *s, Text source, CallWrong *o);
Text call_for_python(Mem *m);                                    // the names of its calls, and what is meant by others, for relay_art.py
void call_shown(Star *s, Text source, CallWrong *o);
extern const char *const call_EXAMPLES[]; extern const size_t call_N_EXAMPLES;           // one of every call that something must be said to
