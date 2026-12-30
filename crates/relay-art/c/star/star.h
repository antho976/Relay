// The recipe language (Starlark) in C: reads a recipe's text, checks it and runs it, as starlark-rust 0.14 does with the
// dialect of src/lib.rs, to the same values, the same printing and the same words for what is wrong.
//
//   Star *s = star_open(&mem, &rules);
//   star_give(s, "rect", star_native(s, &RECT));         // what the recipe can name beside the language's own
//   if (!star_run(s, text, n)) .. star_wrong(s) ..       // where, and why
//
// A recipe may be anything: whatever it holds, `star_run` comes back. What it can use up is bounded by `StarRules`.
#pragma once
#include "base/safe.h"

typedef struct Star Star;
typedef struct { const char *p; size_t n; } Text;                    // UTF-8, not ended by a zero
#define T(s) ((Text){(s), sizeof(s) - 1})

typedef struct {
    size_t steps;        // statements it may run
    double seconds;      // and how long it may take, 0: for ever
    size_t bytes;        // the room it may use
    uint32_t calls;      // calls within calls
    uint32_t deep;       // lists within lists that are compared, hashed or printed
    uint32_t nest;       // brackets and blocks within each other in its text
    size_t stack;        // bytes of the thread's stack it may use
    const char *file;    // what the text is called: its functions print as file.name
} StarRules;
StarRules star_rules(void);                                          // what the tool allows

typedef struct { bool wrong, at; uint32_t from, to, line, col; Text why; } StarWrong;   // line and col from 1, 0 where there is no place

// ---- values
typedef enum { V_UNSET, V_WRONG, V_NONE, V_BOOL, V_INT, V_NUM, V_BIG, V_TEXT, V_BYTES, V_LIST, V_TUPLE, V_DICT, V_RANGE, V_STRUCT,
    V_DEF, V_NATIVE, V_BOUND, V_PARTIAL, V_SPACE, V_ELLIPSIS, V_TYPE, V_CHARS, V_HOST, V_CELL } ValKind;
typedef struct Str Str; typedef struct Big Big; typedef struct List List; typedef struct Dict Dict; typedef struct Host Host;
typedef struct Val Val;
struct Val { uint32_t kind; union { bool b; int64_t i; double d; Str *text; Big *big; List *list; Dict *dict; Host *host; void *any; }; };

struct Str { uint32_t hash; bool hashed; size_t n, chars; char p[]; };                   // chars: 0 while not counted
struct List { Val *p; size_t n, cap; uint32_t held; };                                   // held: walked over, so not to be changed
typedef struct HostType HostType;
struct Host { const HostType *type; void *of; };                                         // a thing of the tool's own

static inline bool wrong(Val v) { return v.kind == V_WRONG; }
static inline bool given(Val v) { return v.kind != V_UNSET; }
static inline Val star_none(void) { return (Val){.kind = V_NONE, .i = 0}; }
static inline Val star_bool(bool b) { return (Val){.kind = V_BOOL, .i = b}; }
static inline Val star_int(int64_t i) { return (Val){.kind = V_INT, .i = i}; }
static inline Val star_num(double d) { return (Val){.kind = V_NUM, .d = d}; }
Val star_text(Star *s, Text t);
Val star_tuple(Star *s, const Val *of, size_t n);
Val star_list(Star *s, const Val *of, size_t n);
Val star_dict(Star *s);
bool star_true(Val v);                                                                  // what `if v:` goes by
Val star_get(Star *s, Val dict, Val key);                                                // V_UNSET: it is not in there
bool star_afford(Star *s, size_t n, size_t size);                                        // asked before room that a recipe can make large. False: told
bool star_put(Star *s, Val dict, Val key, Val value);                                    // false: the key cannot be one
Val star_host(Star *s, const HostType *type, void *of);
Val star_space(Star *s, const char *name);                                               // `math`: names under one name, filled by star_give_in
void star_give(Star *s, const char *name, Val v);
void star_give_in(Star *s, Val space, const char *name, Val v);

Text star_repr(Star *s, Val v);                                      // as repr() and as str(): both hold as long as the run
Text star_str(Star *s, Val v);
bool star_escaped(uint32_t c);                                        // a letter that the Rust's {:?} writes as \u{..}
Text star_lower(Star *s, Text t);                                     // in small letters, as the Rust has them
Text star_upper(Star *s, Text t);
bool star_plain_name(Text t, const char *also);                       // letters and digits of any script, or one of `also`; at least one
bool star_one_letter(Text t);                                         // one letter alone, once the spaces round it are off
bool star_tie_below(double d, int64_t decimals);                         // exactly halfway up from its own even digits of so many decimals: serde writes those, {:?} the next
const char *star_type(Val v);                                        // "int", "list", "Asset"
void *star_room(Star *s, size_t bytes);                              // zeroed, 16 bytes aligned, freed with the Mem

/// Everything of a thing that can be walked over, in order. A string cannot. False: told.
bool star_items(Star *s, Val v, const Val **items, size_t *n);
/// Calls a function of the recipe, or any other.
Val star_call(Star *s, Val f, const Val *args, size_t n);
/// Tells a mistake: `return star_fail(s, ..)`. %s char*, %t Text, %q Text as the Rust's {:?}, %v a value as repr() has it, %y its type, %e both, %i int64_t,
/// %g double in the fewest digits that say it.
Val star_fail(Star *s, const char *how, ...);
/// Puts words before those of the mistake that was just told: "tube() `r`: ".
Val star_fail_in(Star *s, const char *how, ...);

// ---- functions and things of the tool's own
/// What an argument may be. Told by the first that is not: "Type of parameter `r` doesn't match, expected `int`, actual .."
enum { P_ANY = 0, P_TEXT = 1, P_INT = 2, P_NUM = 4, P_BOOL = 8, P_NONE = 16, P_TEXTS = 32, P_CALL = 64, P_KINDS = 127,
       P_OPT = 128,          // may be left out: V_UNSET then
       P_POS = 256,          // only by its place
       P_NAMED = 512,        // only by its name
       P_REST = 1024,        // *args: a tuple of what is over
       P_WORDS = 2048 };     // **kwargs: a dict of what has another name
typedef struct { const char *name; uint32_t how; } Param;
typedef struct Native Native;
/// `self`: the value a method is of. `a`: one for each Param, in order, of a kind that is allowed.
typedef Val (*Fn)(Star *s, Val self, const Val *a, const Native *of);
struct Native { const char *name; Fn fn; const Param *params; uint32_t n; const void *more; const char *type; };
#define PARAMS(list) list, sizeof(list) / sizeof *(list)
Val star_native(Star *s, const Native *n);

enum { OP_OR, OP_AND, OP_EQ, OP_NE, OP_LT, OP_GT, OP_LE, OP_GE, OP_IN, OP_NOT_IN, OP_SUB, OP_ADD, OP_MUL, OP_MOD, OP_DIV, OP_FLOOR, OP_BAND, OP_BOR, OP_BXOR, OP_SHL, OP_SHR, OPS,
       OP_PLUS = OPS, OP_MINUS, OP_BNOT };
struct HostType {
    const char *name;
    const Native *methods; size_t n;                                 // sorted or not: found once per place in the text
    Val (*attr)(Star *s, Val self, Text name);                       // what is no method; V_UNSET: there is none. All that follow may be NULL
    Text (*show)(Star *s, Val self);
    bool (*same)(Val a, Val b);                                      // else only itself is the same
    bool (*hash)(Val v, uint64_t *h);                                // else it cannot be a key
    Val (*op)(Star *s, uint32_t op, Val a, Val b, bool turned);      // self is a; turned: written b op a. V_UNSET: it has none
    Val (*call)(Star *s, Val self, const Val *args, size_t n, Val words);
    const HostType *as;                                              // what it can be used as too: `of` is what that has, and its methods are had where it has none of the name
    bool alone;                                                      // a value and nothing more: its methods give a new one and change nothing, so a statement that is only such a call does nothing
};
/// Who is told of such a statement: `call` as it is written, `bevel`, and `of` the value it was asked of, V_SPACE for `solid.box(..)`.
void star_told_lost(Star *s, void (*lost)(Star *s, Text call, Val of));

/// The tool's own way to take options (`bind` of src/starlib.rs): by place or by name, the first `required` must be there, and an
/// unknown one is told with the nearest there is. `a` of the function is then {args, kwargs}.
///
/// What was given and never looked at is a mistake too (src/unread.rs): it is noted when the call is over, and stops the recipe before
/// its next statement; `star_unread` then says which it was. So a Bound is declared with BOUND, which sees to its end.
typedef struct { const char *fname; const char *const *names; size_t n; Val v[128]; Star *s; uint64_t read[2]; } Bound;
#define BOUND(b) Bound b __attribute__((cleanup(star_unbind))); b.n = 0
void star_unbind(Bound *b);
bool star_has(const Bound *b, const char *name);                             // whether the call has such an option at all; no look at it
/// The first option that had no say, and where it stands in the text (or its call, where it is not written out). False: there is none.
bool star_unread(const Star *s, const char **call, const char **option, uint32_t *at);
#define STAR_STOPPED "an option with no say"                         // the mistake that such a recipe is stopped with
bool star_bind(Star *s, Bound *b, const char *fname, const char *const *names, size_t n, size_t required, Val args, Val words);
Val star_in_bound(Bound *b, const char *name);                               // V_UNSET where it was not given, or None
bool bound_num(Star *s, Bound *b, const char *name, double *out);              // these leave `out` as it is where nothing was
bool bound_nums(Star *s, Bound *b, const char *name, double *out, size_t n);   // given, and are false when a mistake was told
bool bound_text(Star *s, Bound *b, const char *name, Text *out);
bool bound_bool(Star *s, Bound *b, const char *name, bool *out);
bool bound_count(Star *s, Bound *b, const char *name, uint32_t least, uint32_t *out);
bool star_failed(const Star *s);                                     // a mistake was told: no more of the call counts
void star_forgive(Star *s);                                          // it was only a try: what was told last is no mistake
bool star_json(Star *s, Val v, Text *out);                           // as json.encode() writes it. False: told
bool star_a_num(Star *s, Val v, const char *what, double *out);      // `what` begins the words: "solid.box() `r`"
bool star_a_list(Star *s, Val v, const char *what, const Val **p, size_t *n);
bool star_a_vec(Star *s, Val v, const char *what, double *out, size_t n);
/// The name nearest to `name`, or NULL.
const char *star_nearest(Star *s, Text name, const char *const *names, size_t n);

// ---- running
Star *star_open(Mem *mem, const StarRules *rules);
bool star_run(Star *s, const char *text, size_t n);
bool star_reads(Star *s, const char *text, size_t n);                // reads and checks the text, runs nothing
const StarWrong *star_wrong(const Star *s);
void star_here(const Star *s, uint32_t *line, uint32_t *col);        // where the call is that runs now
uint32_t star_led(const Star *s);                                    // the line outside every def that led there; 0: no def runs
size_t star_steps(const Star *s);
/// A text of the tool's own, read and run once beside the recipe: its functions are called from C and see what the recipe sees, but neither sees the
/// other's names. While one runs, `star_here` and `star_led` say where the recipe called, and what goes wrong in it is told there, with the book's own line.
typedef struct StarBook StarBook;
StarBook *star_book(Star *s, const char *name, const char *text, size_t n);          // NULL: told. The text is to last as long as the run
Val star_book_has(const StarBook *b, const char *name);                              // what it calls so; V_UNSET: nothing
Val star_book_call(Star *s, StarBook *b, const char *name, const Val *args, size_t n);
bool star_book_runs(const Star *s);
void *star_of(Star *s);                                              // whatever the tool keeps with a run
void star_keep(Star *s, void *of);
/// `math` and `vec`, as src/starlib.rs has them.
void star_math(Star *s, const Native *own, size_t n);
