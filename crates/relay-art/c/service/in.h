// What the files of c/service share.
#pragma once
#include "service/service.h"
#include "told/told.h"
#include "review/body.h"

/// One call: what it is asked, and what it is answered with where something is wrong.
typedef struct { Service *s; Mem *m; const Tree *req; const char *root; ServiceJob *job; MakeTool *tool; Tree *wrong; struct DutyMore *more; bool said_only; bool past; } Duty;      // `said_only`: its answer is words, and no asset's file is wanted (built/built.h)       // past: a version of before is made again, none to keep
void duty_over(Duty *a);                      // body.c: lets go of the figures and the level it made

/// A finished asset, or a tile's pictures, kept as bytes (built/said.c) from one call to the next.
typedef struct KeptThing KeptThing;
struct KeptThing { KeptThing *before, *after; uint8_t key[32]; Mem mem; Bytes b; };
typedef struct { uint64_t id; const ServiceJob *call; char *file, *what; size_t room; double since; } Doing;   // id 0: free
LIST(Doing, Doings);
enum { IDLE_TOOLS = 3 };
struct Service {
    pthread_mutex_t lock;                   // of all below but what has its own
    pthread_cond_t ended;                   // a call is over
    size_t (*left)(void);
    unsigned threads;
    const char *shelf;
    void (*told)(void *of, uint64_t id, const char *what);
    size_t (*down)(void *of, size_t bytes, bool all);
    const char *(*rest)(void *of);
    void *of;
    unsigned most;
    int locks_in, note;
    size_t beside;                          // bytes others hold in its name
    size_t fell;                            // the most that a process held that was killed from outside
    double started;
    ServiceJob *jobs, *last;
    Mem said;                               // what `doings` and `why` hold
    Doings doings;
    uint64_t next;
    Words hinted;                           // of which recipes it was said how a body moves
    bool over, leaving, stale, nobody;
    const char *why;
    double looked;                          // when it was last read how many threads there are, and how many
    unsigned many;
    struct { MakeTool *t; unsigned threads; } idle[IDLE_TOOLS];
    pthread_mutex_t kept_lock;
    KeptThing *kept, *oldest;                    // the last used first
    size_t held, keep, entries, hits, misses;
    pthread_mutex_t locks[SERVICE_LOCKS];   // one export writes what was accepted at a time, one call what is shown
    pthread_mutex_t rests;                  // of `card`: how the graphics card was left, once the end has begun
    const char *card;
    struct OnlookKept *looks;                // the models last looked at, unpacked (c/onlook)
};

/// help.c: what a call of the command line takes; nothing where there is no such call.
Text service_help(Mem *m, const char *cmd);
/// loose.c: JSON, or what Python prints of the same; NULL with what was wrong as it stands.
Tree *service_loose(Mem *m, Text t, JsonWrong *w);
/// NULL to give back where something is wrong.
#define WRONG(a, ...) ((a)->wrong = service_fail((a)->m, __VA_ARGS__), NULL)
/// A text of the request, with a 0 behind it; NULL when it has none of that name.
const char *duty_said(Duty *a, const Tree *of, const char *key);
bool duty_number(const Tree *of, const char *key, double *out);
bool duty_place(const Tree *v, V3 *out);      // [x, y, z]
Words duty_names(Duty *a, const char *key);
bool duty_among(const Words *l, const char *w);
double duty_round2(double x);
Tree *duty_span(Mem *m, const RSpan *at);
bool duty_may_use(Mem *m, const char *root, const Tree *req);                // whether a session may write there
const char *duty_write_new(Mem *m, const char *path, const void *p, size_t n);
/// One at a time for what is read, changed and written again: of the calls of a daemon by service_lock, of one with no daemon beside it (`--local`) by the
/// folder `rel` lies in. Not to be asked for while such a folder is held. False with `wrong`: it was told to stop while it waited.
bool duty_alone(Duty *a, int which, const char *rel, int *held);
void duty_alone_done(Duty *a, int which, int held);
void duty_names_kept(const char *dir);                                // the names that files have in a folder now are on the drive too

// ---- made.c: recipes run and built for a call
typedef struct { BuiltRecipe r; BuiltOnes ones; double eval_ms; Bytes text; } Made;
/// What `art.toml` says; false with `wrong`.
bool duty_config(Duty *a, CheckConfig *out);
void duty_warned(Mem *m, const RRecipe *r, Tree *v);                       // build.c: what a recipe was told of while it ran, for who asks for its files too
/// Why that file is none, by what it is called: a model, a picture, a folder. NULL: it may be one.
const char *duty_no_recipe(Mem *m, const char *rel, const char *path);
bool duty_recipe(Duty *a, const char *rel, Made *out);                     // read and run, nothing made
bool duty_run(Duty *a, const char *rel, Made *out);                        // the same of the text that `out` has
bool duty_made(Duty *a, const char *rel, const Words *only, Made *out);
bool duty_make(Duty *a, const char *rel, const Words *only, Made *out);    // of a recipe that was run
bool duty_texels(Duty *a, const char *rel, const char *name, SheetTexels *to);    // the surface under each pixel of its pictures; false with `wrong`
void duty_noted(Duty *a, const char *rel, const BuiltRecipe *r);              // a version was made that holds: c/since keeps it. `r` NULL: of a model's file
bool duty_goes_on(void *of);                                              // whether anybody waits for a Duty's answer
bool duty_file(Duty *a, const Built *b, Bytes *out);                       // show.c: its .glb with its pictures in it
const char *duty_key(Duty *a, const Built *b);                            // what it is, 64 letters of 0 to f
const BuiltOne *duty_one(const BuiltOnes *l, const char *name);           // NULL
Tree *duty_told(Mem *m, const char *file, const MakeWrong *w);           // what is wrong with a recipe, as an answer
bool duty_tile(Duty *a, const RTile *t, Maps *out, bool *cached);
bool duty_tile_small(Duty *a, const RTile *t, uint32_t most_, Maps *out, bool *cached);   // no wider than `most_` pixels, unless that is 0
typedef struct { const RTile *t; const char *name; Maps *maps; bool cached; } TileOne;
LIST(TileOne, TileOnes);
bool duty_tiles(Duty *a, const RRecipe *r, const Words *only, TileOnes *out);   // those of these names, all if there are none; side by side
LIST(CheckSaid, CheckSaids);
CheckSaids duty_checked(Duty *a, const Made *of, const CheckConfig *cfg);       // what check_asset says of each of its `ones`; side by side
bool duty_figure_file(const char *path);
Tree *duty_sheets(Duty *a, const char *rel, bool clean);                   // pictures.c: where `look` has drawn the whole and the nearest of a new file, or NULL; `clean`: no error was found in it
Tree *duty_probed(Duty *a, const char *rel);                              // probed.c: `check` of a model's file
/// Of a model's file, or of the bytes of one, each place of each finding that has one, for a picture; those named in `more` alone where it names any. `checks`: the
/// findings are these, of a recipe's model, and the file says only where they are and which faces. What has no place is named in `rest`.
struct SightFaultsOf;
bool duty_probe_places(Duty *a, const char *rel, const Bytes *file, const CheckFindings *checks, struct SightFaultsOf *out);
void duty_great(Duty *a, const char *rel, Tree *v);       // of a .glb: its few great faults, as `wrong` of an answer that shows it
bool duty_probe_found(Duty *a, const char *rel, Tree **out);              // its findings as `check` has them of a recipe
bool duty_probe_made(Duty *a, const char *rel, const Words *only, Made *out);  // its parts as what a recipe makes; `all`: as one
Tree *duty_turned(Duty *a, const char *rel, const Tree *q);                 // `query` with turn= of a model's file
Tree *duty_maps_told(Mem *m, const Maps *maps);
const RAssetRecipe *duty_asset(const RRecipe *r, const char *name);       // the first of that name; NULL
bool kept_get(Service *s, Mem *m, const uint8_t key[32], Bytes *out);
size_t kept_down(Service *s, size_t bytes, bool all);                    // so much goes, the longest unused first; `all`: or nothing. What went
void kept_put(Service *s, const uint8_t key[32], const Bytes *b);

// ---- accept.c
typedef struct { const char *name, *clip; const Tree *found; const char *whole; } Flaw;        // whole: what it is a state of (a.stages()), or NULL
LIST(Flaw, Flaws);
typedef struct { const char *check, *of, *why; } Accept;
LIST(Accept, Accepts);
typedef struct { Flaw is; const char *why; } Taken;
LIST(Taken, Takens);
typedef struct { Takens taken; Flaws left; Words unused; } Sifted;
void flaw_in(Mem *m, const char *name, const char *clip, const Tree *found, Flaws *out);
void flaw_worst_first(Mem *m, Flaws *l);
const char *flaw_line(Mem *m, const Flaw *f);
bool flaw_accepts(Duty *a, Accepts *out);
Sifted flaw_sift(Mem *m, Flaws all, const Accepts *by);
Tree *flaw_refusal(Mem *m, const Sifted *s, bool force);
Tree *flaw_accepted(Mem *m, const Sifted *s, const char *name);           // NULL for nothing
/// What stood there of these models and passes now; NULL with `wrong`.
Tree *flaw_record(Duty *a, const char *recipe, const Words *made, bool whole, const Sifted *now);

Tree *duty_do_faults(Duty *a);                    // faults.c: `view` with overlay="faults"

// ---- the calls: each NULL with `wrong`
const Tree *duty_meant(Mem *m, const Tree *req, const char *op);       // the same call in this tool's own names
Tree *duty_wrong(Duty *a, const char *op);  // NULL when it is asked as it is to be
Tree *duty_do_build(Duty *a);
Tree *duty_do_check(Duty *a);
Tree *duty_do_query(Duty *a);
Tree *duty_do_where(Duty *a);
Tree *duty_do_export(Duty *a);
Tree *duty_do_diff(Duty *a);
Tree *duty_do_show(Duty *a);
Tree *duty_do_door(Duty *a);                      // service/door.c, door/: a maker's own arrays
// pictures.c
Tree *duty_do_view(Duty *a);
bool duty_do_form(Duty *a, const char *rel, Tree **out);      // judge.c: a look at the form alone, made as a draft; false: it is made whole as ever
Tree *duty_do_sight(Duty *a);                     // the same of a file, or asked as c/sight has it
Tree *duty_do_film(Duty *a);
Tree *duty_do_render(Duty *a);
Tree *duty_do_effect(Duty *a);
// adopt.c
Tree *duty_do_adopt(Duty *a);

// fine.c
Tree *duty_do_fine(Duty *a);
bool duty_file_body(Duty *a, const char *rel, BodyOf *out);        // judge.c: what a .glb holds, with its looks
// draped.c
Tree *duty_do_settle(Duty *a);
Tree *duty_do_taut(Duty *a);
Tree *duty_do_rays(Duty *a);
Tree *duty_origin(Duty *a, const char *rel);                               // what is kept of where a file came from; NULL
Tree *duty_do_grain(Duty *a);
/// Two versions of a model beside each other, written: what `diff` says of it. NULL with `wrong`.
Tree *duty_beside(Duty *a, const Built *x, const Built *y, uint32_t size);
// ready.c
Tree *duty_do_ready(Duty *a);
// moves.c: what moves (figure.h)
Tree *duty_do_rig(Duty *a);
Tree *duty_do_trace(Duty *a);
Tree *duty_film_figure(Duty *a);
Tree *duty_do_convert(Duty *a);
// judge.c
Tree *duty_do_match(Duty *a);
Tree *duty_do_review(Duty *a);
Tree *duty_do_brief(Duty *a);
Tree *duty_do_snap(Duty *a);
Tree *duty_do_eye(Duty *a);
Tree *duty_do_look(Duty *a);                      // pictures.c: any model's file as its maker has to see it
Tree *duty_since(Duty *a, const char *rel, const char *with);              // a recipe now, against `last` or `HEAD`
Tree *duty_measure(Duty *a, const char *rel, const Tree *q);
Tree *duty_walk(Duty *a, const char *rel, const Tree *q);            // tread.c
Tree *duty_pieces(Duty *a, const char *rel, const Tree *q);               // pieces.c: {"kit": ..}, whether a set of pieces fits
Tree *duty_kits(Mem *m, const RRecipe *r);                               // the same: what a manifest says of its sets
/// What a brief asks for and is not there, as faults that hold an export back; `by`: the recipe as it was run. False with `wrong`.
bool duty_brief(Duty *a, const char *rel, const Made *by, const Words *only, Flaws *out);
void duty_do_shown_again(Duty *a, Tree *answer);
