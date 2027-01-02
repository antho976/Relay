// What the parts of c/star share among themselves. Who uses the language includes star.h only.
#pragma once
#include <math.h>
#include <stdarg.h>
#include <string.h>
#include "star/star.h"

// ---- things in memory
struct Big { bool minus; size_t n; uint32_t at[]; };                 // lowest first, the last is never 0; never one that an int64_t holds
typedef struct { Val key, value; uint32_t hash; } Pair;
struct Dict { Pair *p; size_t n, cap; uint32_t *slots; size_t mask; uint32_t held; };  // in the order it was filled; slots from 9 on: place + 1
typedef struct { size_t n; Val p[]; } Tuple;
typedef struct { int32_t from, to, step; } Range;
typedef struct { size_t n; Pair p[]; } Struct;                       // keys are texts
typedef struct { const char *name; Dict names; } Space;
typedef struct { const Native *of; Val self; } BoundTo;
typedef struct { Val f; Tuple *pos; Dict *named; } Partial;
typedef struct { Str *of; bool chars; } Chars;                       // what "ab".elems() gives
typedef struct Type Type;
struct Type { enum { TY_ANY, TY_BOOL, TY_INT, TY_FLOAT, TY_STR, TY_NONE, TY_LIST, TY_DICT, TY_TUPLE, TY_TUPLE_OF, TY_FN, TY_OTHER, TY_UNION, TY_STRUCT, TY_TYPE } what; size_t n; const Type *const *of; const char *name; };
static inline Tuple *tuple_of(Val v) { return v.any; }
static inline bool is_num(Val v) { return v.kind == V_INT || v.kind == V_NUM || v.kind == V_BIG; }
static inline bool is_int(Val v) { return v.kind == V_INT || v.kind == V_BIG; }
static inline bool in_32(Val v) { return v.kind == V_INT && v.i >= INT32_MIN && v.i <= INT32_MAX; }
static inline Val val_of(ValKind k, void *p) { return (Val){.kind = k, .any = p}; }
static inline Text text_of(const Str *s) { return (Text){s->p, s->n}; }
static inline bool same_text(Text a, Text b) { return a.n == b.n && (!a.n || memcmp(a.p, b.p, a.n) == 0); }
static const Val WRONG = {.kind = V_WRONG}, UNSET = {.kind = V_UNSET};

// ---- the text, read
typedef enum {
    // what gives a value
    N_CONST, N_TEXTS, N_LOCAL, N_CELL, N_MODULE, N_NAME, N_TUPLE, N_LIST, N_DICT, N_CALL, N_DOT, N_INDEX, N_INDEX2, N_SLICE, N_NOT, N_MINUS, N_PLUS, N_BNOT,
    N_OP, N_IF, N_LAMBDA, N_LISTS, N_DICTS, N_ELLIPSIS, N_FSTRING,
    // arguments, parameters, the loops of a comprehension
    N_POS, N_NAMED, N_STAR, N_WORDS, N_PARAM, N_ARGS, N_KWARGS, N_BARE_STAR, N_SLASH, N_FOR_IN, N_WHERE,
    // what does something
    N_BLOCK, N_EXPR, N_ASSIGN, N_CHANGE, N_BRANCH, N_FOR, N_DEF, N_RETURN, N_BREAK, N_CONTINUE, N_PASS, N_LOAD } NodeKind;
typedef struct Node Node; typedef struct Def Def;
struct Node {
    uint8_t kind, op;
    uint32_t from, to, line;                 // bytes of the text; the line of `from` is found when it is asked for
    uint32_t n, slot;                        // of `kids`; of the variable, in the frame or the module
    Node *a, *b, *c, *d, **kids;
    Str *name, **names; Val val; Def *def;   // names: of the arguments given by name, which come after the `slot` ones given by place
    const void *seen; const Native *method;  // the kind of thing whose method was found here last, and the method
};
typedef struct { Str *name; Node *deflt, *type; uint32_t from; bool named; } Slot;       // a parameter; its value is in the slot of the same number. named: only by its name
struct Def {
    Str *name; Text full; const Node *node; Node *body, *ret; bool typed, lambda;
    Slot *params; uint32_t n_params, n_places, rest, words;      // how many can be given by place; which are *args and **kwargs, or NO
    uint32_t n_slots, n_cells, n_outer;
    Str **slot_names;
    uint32_t *cells;                                             // variables that a function in it uses live in a cell that both hold
    struct { uint32_t outer, here; } *shared;                    // and which are taken over from the function it stands in
};
typedef struct { Def *def; Val *outer, *deflt; const Type **types; const Type *ret; } Fun;   // types: NULL where nothing is said
#define NO UINT32_MAX
#define RAN 24

/// A text of the tool's own that a recipe has calls of. `now`, `led`: where the recipe stands while a call of it runs.
struct StarBook { const char *name; Text text; uint32_t *line_at; size_t line_n; Val *module; Str **module_names; size_t n_module; const Node *now, *led; };

// ---- one run
struct Star {
    Mem *mem; StarRules rules;
    StarWrong wrong; bool failed, plain, spent;   // plain: the words are the reader's own, a place is known; spent: its time or its room is used up, which nobody may forgive
    char *room; size_t left, used;           // the room that is given out next; what was asked for in all
    const char *floor;                       // the stack must stay above this
    size_t steps, work; double until;
    Text text; Str *file;
    uint32_t *line_at; size_t line_n;        // where each line of the text begins
    Dict globals; Val *module; Str **module_names; size_t n_module;
    Val *stack, *stack_end, *spare, *spare_end;   // values of the calls that run
    uint32_t calls, deep;
    const Node *now, *back;                  // the call that runs; the `return` that was come to last
    const Node *led;                         // the call, outside every def, of the def that runs; NULL: none does
    const StarBook *book;                    // the outermost of the tool's own texts that runs now, NULL: none; where the recipe stood when it was asked is in it
    const struct Shown { const struct Shown *up; const void *p; } *shown;   // the things that are being printed now, each in the last
    void (*lost)(Star *s, Text call, Val of);     // told of a statement that only makes a value
    const Node *made; Val made_of;           // the last call that made one, and of what
    const char *unread_call, *unread_option;      // the first option that was given and not looked at
    struct { uint32_t from, to; } ran[24]; size_t n_ran;   // the statements that ran last, the newest at (n_ran - 1) % RAN
    void *of; Str *empty, *letters[128]; 
    Dict words;                              // every name of the text once
};

// room.c: what is given out of a run's own room, and how a mistake is told
void *star_in_room(Star *s, size_t bytes);                         // zeroed. It is given even past the limit: whoever asks for much asks `afford` first
bool star_in_afford(Star *s, size_t n, size_t size);               // false: told
bool star_in_tock(Star *s, size_t work);                           // for a step that costs more than one
static inline bool tick(Star *s) {                         // in every loop that a recipe can make long. False: told
    if (__builtin_expect(s->used > s->rules.bytes || (s->work & 4095) == 4095, 0)) return star_in_tock(s, 1);
    s->work++;
    return true;
}
bool too_low(Star *s);
static inline bool low(Star *s) { return __builtin_expect((const char *)__builtin_frame_address(0) <= s->floor, 0) && too_low(s); }  // the stack is nearly used up: told
typedef struct { Star *s; char *p; size_t n, cap; } Buf;
void star_in_put(Buf *b, const char *p, size_t n);
void put_s(Buf *b, const char *zero_ended);
void put_c(Buf *b, char c);
void put_letter(Buf *b, uint32_t c);
void put_how(Buf *b, const char *how, va_list with);
Text buf_text(const Buf *b);
void tell_at(Star *s, uint32_t from, uint32_t to);         // where the mistake was, if that is not known yet

// num.c
Val num_big(Star *s, bool minus, const uint32_t *at, size_t n);        // an int, big or not
Val num_read(Star *s, Text digits, uint32_t base);                     // V_UNSET: no number
bool num_of(Val v, double *d);
double big_num(const Big *b);
void put_int(Buf *b, Val v, uint32_t base, bool upper);                // without its sign when base is not 10
void put_short(Buf *b, double d);                                      // `{}` of Rust: fewest digits, never an exponent
void put_digits(Buf *b, double d, bool upper);                         // halfway between two: the upper as {:?} has it, or the even as serde
void put_num(Buf *b, double d, char e);                                // as the language prints it
void put_fixed(Buf *b, double d);
void put_sci(Buf *b, double d, char e, bool strip);
Val num_op(Star *s, uint32_t op, Val a, Val b);                        // both numbers. V_UNSET: not for these
Val num_minus(Star *s, Val a);
Val num_bnot(Star *s, Val a);
int num_cmp(Val a, Val b);
bool num_same(Val a, Val b);
uint64_t num_hash(Val v);
bool num_32(double d, int32_t *i);
Val num_whole(Star *s, double d);                                      // V_UNSET: no whole number says it
bool read_num(Star *s, Text t, double *d);

// text.c
Str *str_new(Star *s, size_t n);
Str *str_make(Star *s, Text t);
Str *str_word(Star *s, Text t);                                        // the same Str for the same name
size_t str_chars(Str *t);
uint32_t str_hash(Str *t);
uint32_t star_in_letter(const char **p, const char *end);                      // the next one, of text that is known to be good
bool good_text(const char *p, size_t n);
bool is_alpha(uint32_t c); bool is_numeric(uint32_t c); bool is_space(uint32_t c);
void put_repr(Buf *b, Text t);
void put_debug(Buf *b, Text t);                                        // `{:?}` of Rust
// fill.c
typedef struct { char fill, to, sign; bool nought; size_t wide; int places; } FillHow;     // to: < > ^ or = (between sign and digits), 0 not said; places: -1 not said
bool fill_read(Star *s, Text t, bool old, FillHow *o, size_t *took);   // old: as after a %; false: told
void fill_put(Buf *b, Text t, const FillHow *h, bool number);
Text fill_letters(Text t, int most);
void fill_real(Buf *b, double d, char kind, int places);
bool fill_new(Buf *b, Val v, Text said);                               // what stands after the : in {:03d}; false: told

Val text_percent(Star *s, Str *how, Val with);
Val text_slice(Star *s, Str *t, Val from, Val to, Val step);
Val text_at(Star *s, Str *t, Val at);
bool text_find(Text in, Text what, size_t *at);
extern const Native TEXT_METHODS[]; extern const size_t N_TEXT_METHODS;

// value.c
typedef struct { const Val *pos; size_t n; const Val *named; Str *const *names; size_t n_named; Val star, words; } Given;   // the arguments of a call
bool star_in_truth(Val v);
int star_in_same(Star *s, Val a, Val b);                                       // 0, 1, or -1 when a mistake was told
bool star_in_order(Star *s, Val a, Val b, int *is);
bool hash_of(Star *s, Val v, uint32_t *h);
void put_val(Buf *b, Val v);                                           // repr()
void put_str(Buf *b, Val v);                                           // str()
Val dict_new(Star *s, size_t want);
bool dict_set(Star *s, Dict *d, Val k, uint32_t h, Val v);             // true: it was there already
Pair *dict_get(Star *s, const Dict *d, Val k, uint32_t h);
Pair *dict_text(const Dict *d, Str *k);
void dict_drop(Star *s, Dict *d, size_t at);
void dict_copy(Star *s, Dict *to, const Dict *from);
bool list_push(Star *s, List *l, Val v);
Val star_in_length(Star *s, Val v);
Val get_at(Star *s, Val of, Val at);
Val get_slice(Star *s, Val of, Val from, Val to, Val step);
bool set_at(Star *s, Val of, Val at, Val v);
Val val_op(Star *s, uint32_t op, Val a, Val b);
Val val_change(Star *s, uint32_t op, Val a, Val b);                    // a += b, in place where it can be
Val val_sign(Star *s, uint32_t op, Val a);                             // + - ~ before a value
Val get_attr(Star *s, Val of, Str *name, const Native **method);       // V_UNSET: there is none, or it is *method
Val no_attr(Star *s, Val of, Str *name);
bool as_32(Star *s, Val v, const char *how, int32_t *i);
// Walks over anything that can be: a list or dict cannot be changed meanwhile, until walk_end.
typedef struct { Val of; const Val *p; size_t at, n; const char *c, *end; } Walk;
bool star_in_walk(Star *s, Walk *w, Val v);                                    // false: told
bool walk_next(Star *s, Walk *w, Val *v);
void walk_end(Walk *w);

// run.c, host.c, lib.c
Val star_in_call(Star *s, Val f, const Given *g);
Val star_in_native(Star *s, const Native *n, Val self, const Given *g);
bool type_check(Star *s, const Type *t, Val v);
const Type *type_new(Star *s, Val v);                                  // NULL: told
void put_type(Buf *b, const Type *t);
void lib_give(Star *s);
Text text_low(Star *s, Text t);                                        // as lower() has it
extern const Native star_in_LEN;                                               // `more` of len()
extern const Native star_in_RAW;                                               // `more` of a native that gets its `Given` as it is, in a[0].any
bool given_words(Star *s, const Given *g, Dict **d);                   // all that was given by name, in one new dict
bool given_places(Star *s, const Given *g, size_t least, size_t most, Val *out);
extern const Native LIST_METHODS[], DICT_METHODS[], TYPE_METHODS[], BYTES_METHODS[]; extern const size_t N_LIST_METHODS, N_DICT_METHODS, N_TYPE_METHODS, N_BYTES_METHODS;
const Native *type_methods(Val v, size_t *n);
const char *near_name(Str *name, const char *const *names, size_t n);

// parse.c, check.c
Node *star_in_parse(Star *s, StarWrong *soft);                                 // NULL: told. soft: what is wrong too, but told only if nothing worse is
bool star_in_check(Star *s, Node *tree, Def *module);                          // finds what each name means, before anything runs
Node *node_new(Star *s, uint32_t kind, uint32_t from, uint32_t to);
void node_add(Star *s, Node *n, Node *kid);

/// The language's own mistake at a place of the text.
Val fail_at(Star *s, uint32_t from, uint32_t to, const char *how, ...);
int64_t range_len(const Range *r);                                     // -1: more than an int has
Val type_index(Star *s, Val of, Val a, Val b);                         // list[int], dict[str, int]; V_UNSET: it is no type
Val type_or(Star *s, Val a, Val b);
const Type *type_either(Star *s, const Type *a, const Type *b);         // A | B
Val no_op(Star *s, const char *op, Val a, Val b);                      // "Operation `op` not supported .."; b may be V_UNSET
const char *op_name(uint32_t op);
