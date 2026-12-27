// What the files of c/service share.
#pragma once
#include "service/service.h"
#include "told/told.h"

/// One call: what it is asked, and what it is answered with where something is wrong.
typedef struct { Service *s; Mem *m; const Tree *req; const char *root; ServiceJob *job; MakeTool *tool; Tree *wrong; } Ask;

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
    const char *shelf, *const *worker;
    double started;
    ServiceJob *jobs, *last;
    Mem said;                               // what `doings` and `why` hold
    Doings doings;
    uint64_t next;
    bool over, leaving, stale;
    const char *why;
    double looked;                          // when it was last read how many threads there are, and how many
    unsigned many;
    struct { MakeTool *t; unsigned threads; } idle[IDLE_TOOLS];
    pthread_mutex_t kept_lock;
    KeptThing *kept, *oldest;                    // the last used first
    size_t held, keep, entries, hits, misses;
    pthread_mutex_t records, shows;         // one export writes what was accepted at a time, one call what is shown
};

/// NULL to give back where something is wrong.
#define WRONG(a, ...) ((a)->wrong = service_fail((a)->m, __VA_ARGS__), NULL)
/// A text of the request, with a 0 behind it; NULL when it has none of that name.
const char *ask_said(Ask *a, const Tree *of, const char *key);
bool ask_number(const Tree *of, const char *key, double *out);
bool ask_place(const Tree *v, V3 *out);      // [x, y, z]
Words ask_names(Ask *a, const char *key);
bool ask_among(const Words *l, const char *w);
double ask_round2(double x);
Tree *ask_span(Mem *m, const RSpan *at);
bool ask_may_use(Mem *m, const char *root, const Tree *req);                // whether a session may write there
const char *ask_write_new(Mem *m, const char *path, const void *p, size_t n);

// ---- made.c: recipes run and built for a call
typedef struct { BuiltRecipe r; BuiltOnes ones; double eval_ms; Bytes text; } Made;
/// What `art.toml` says; false with `wrong`.
bool ask_config(Ask *a, CheckConfig *out);
bool ask_recipe(Ask *a, const char *rel, Made *out);                     // read and run, nothing made
bool ask_made(Ask *a, const char *rel, const Words *only, Made *out);
const BuiltOne *ask_one(const BuiltOnes *l, const char *name);           // NULL
bool ask_tile(Ask *a, const RTile *t, Maps *out, bool *cached);
/// Refuses what a recipe has that only C still to come could answer for: figures of these names, things that fall, a place.
bool ask_later_in(Ask *a, const Made *of, const Words *only, bool level);
bool ask_figure_file(const char *path);
Tree *ask_maps_told(Mem *m, const Maps *maps);
const RAssetRecipe *ask_asset(const RRecipe *r, const char *name);       // the first of that name; NULL
bool kept_get(Service *s, Mem *m, const uint8_t key[32], Bytes *out);
size_t kept_down(Service *s, size_t bytes, bool all);                    // so much goes, the longest unused first; `all`: or nothing. What went
void kept_put(Service *s, const uint8_t key[32], const Bytes *b);

// ---- accept.c
typedef struct { const char *name, *clip; const Tree *found; } Fault;
LIST(Fault, Faults);
typedef struct { const char *check, *of, *why; } Accept;
LIST(Accept, Accepts);
typedef struct { Fault is; const char *why; } Taken;
LIST(Taken, Takens);
typedef struct { Takens taken; Faults left; Words unused; } Sifted;
void fault_in(Mem *m, const char *name, const char *clip, const Tree *found, Faults *out);
void fault_worst_first(Mem *m, Faults *l);
const char *fault_line(Mem *m, const Fault *f);
bool fault_accepts(Ask *a, Accepts *out);
Sifted fault_sift(Mem *m, Faults all, const Accepts *by);
Tree *fault_refusal(Mem *m, const Sifted *s, bool force);
Tree *fault_accepted(Mem *m, const Sifted *s, const char *name);           // NULL for nothing
/// What stood there of these models and passes now; NULL with `wrong`.
Tree *fault_record(Ask *a, const char *recipe, const Words *made, bool whole, const Sifted *now);

// ---- the calls: each NULL with `wrong`
Tree *ask_wrong(Ask *a, const char *op);  // NULL when it is asked as it is to be
Tree *ask_do_build(Ask *a);
Tree *ask_do_check(Ask *a);
Tree *ask_do_query(Ask *a);
Tree *ask_do_where(Ask *a);
Tree *ask_do_export(Ask *a);
Tree *ask_do_diff(Ask *a);
Tree *ask_do_show(Ask *a);
Tree *ask_do_later(Ask *a);                     // later.c
Tree *ask_do_not_yet(Ask *a, const char *what);      // "not in C yet: .."
void ask_do_shown_again(Ask *a, Tree *answer);
