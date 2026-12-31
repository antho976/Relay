// Hair as strands: the few guides that lead it, and the many strands made from them. The C of src/groom, to the last bit.
//
// Only the guides are kept, some hundreds of lines of `style.points` points, and a root for each strand: which guides it goes by, which
// locks it is of. Where a strand goes is made when it is asked for (`groom_strands`), from the guides as they stand in a pose, so a clip
// moves a head of a hundred thousand strands by moving a thousand guides. All luck is from a strand's own number.
//
//   Groom *g; if (!groom_grow(m, recipe, f, bare, human, NULL, &with, &g, &why)) ..;
//   GroomPosed p = groom_posed(m, g, moves, groom_points(g), threads);  GroomStrands s = groom_strands(m, g, &p, 1, threads);
//
// What a recipe says of it is RGroomRecipe (recipe/said.def). What a call makes lies in the Mem it is given; what it needs meanwhile does not.
// Handed in: `GroomWith`.
#pragma once
#include "human/human.h"
#include "human/skull.h"
#include "groom/look.h"
#include "groom/own.h"
#include "stuff/growth.h"

/// Most strands in one call, and in all of a figure: about 40 bytes each kept and 12 a point drawn.
enum { GROOM_MOST = 400000, GROOM_OWN_MOST = 1000000 };
/// A lock that hangs in the face goes by its own guide alone: so many groups on from its side's.
enum { GROOM_WISP = 1000 };
#define GROOM_FAR 9.f               /* further than hair is asked about, in its centimetres */

// ---- what a beast's hide says of its hair (beast::coat::Hide), handed in by the part that makes beasts
typedef struct { V3 way; float long_, thick; } HideHair;                                   // coat::Hair
typedef struct { float much, long_; V3 first; float stiff, gap; V3 fall; bool tail; } HideLong;      // coat::Long
/// Places `q` are in heights at the withers, `p` in metres.
typedef struct {
    const void *of;
    HideHair (*hair)(const void *of, V3 p, V3 n);
    bool (*hangs)(const void *of, V3 p, HideLong *out);
    V3 (*falls)(const void *of, V3 p, const HideLong *own), (*way)(const void *of, V3 q, V3 n);
    float (*tuft)(const void *of, V3 q), (*close)(const void *of, V3 q), (*bare)(const void *of, V3 p), (*long_)(const void *of, V3 p);
    const char *kind;
    float size, ear_size, mane, coat;           // the withers' height; plan: skull.ear_size[0], mane, the thickest of `coat` (its third numbers)
    bool brush;                                 // plan.brush is not empty
    V3 ear_ahead;                               // head.ear_axes()[2]
    bool beard;                                 // hair hangs from its chin
    bool tufted;                                // all its long hair is a tuft, that beard or the end of its tail: as many strands as those take
} GroomHide;

/// How skin was moved since a person's body was made: `to` is where the place `from` was, `there` what `here` was, `large` how much larger a length was.
typedef struct { bool is; V3 from, to, here[3], there[3]; float large; } GroomWas;
/// A body that was taken apart: which of its `n` moves the skin next to a place went with, from 1 on, 0 for none, and each of them.
typedef struct { const void *of; uint32_t n; uint32_t (*which)(const void *of, V3 p); GroomWas (*by)(const void *of, uint32_t k); } GroomMoved;

/// What hair needs that other parts make.
typedef struct {
    const HeadLore *lore;                       // skull_lore: for a human's face
    const GrowthGround *ground;                 // where hair grows on the usual head
    const GroomHide *hide;                      // the beast it grows on, or NULL
    const GroomMoved *moved;                    // NULL: its body is as it was made
    const GroomOwn *own;                        // of a groom with a file of its own numbers: those
    unsigned threads;
} GroomWith;

// ---- what grew
/// Where a strand grows and what leads it.
typedef struct {
    V3 at;
    uint16_t by[3];
    bool loose;                 // it goes its own way, out of its lock
    bool under;                 // it is wool, under the long hair of a coat
    float w[3];
    uint32_t lock[2];           // its large lock and its small one
    uint32_t part;              // which of the parts long hair falls into by its own weight it is of, from 1; 0 for none
    float long_, wide;          // how long it is, a share of its guides, and how thick, of the usual
} GroomRoot;
LIST(GroomRoot, GroomRoots);
/// What a face shape at its full does to a hair: how far its root goes, and how the hair turns about it (the axis, as long as the angle).
typedef struct { V3 go, turn; } GroomStir;
LIST(GroomStir, GroomStirs);
typedef struct { uint32_t shape; GroomStirs by; } GroomShape;
LIST(GroomShape, GroomShapes);
/// Skin hair grows from: for the cap, how much grows at each point. mid: the middle of the head, round which it is laid flat. heads: of a body taken
/// apart, for each of its heads its middle, its sideways way and its way up; all of them are laid on the same picture.
typedef struct { V3s at, up; Floats much; Hangs hang; Tris tris; V3 mid; V3s heads; } GroomCap;
typedef struct { float c[4]; } V4;
LIST(V4, V4s);

typedef struct Groom Groom;
struct Groom {
    const char *kind, *mat;
    RStyle style;
    RLook look;
    uint32_t seed;
    float cm;                   // the length of the head's centimetre, metres
    size_t n;                   // points a guide
    V3s guides;
    V4s ground;                 // at each point the way out of what lies under it, and how far out of that it is
    Floats roof;                // how far it is up to what presses on it
    Hangs hang;                 // what each point of a guide hangs on
    GroomRoots roots, locks[2];
    V3s tie;                    // the share of each guide's length at which it is drawn together, how far along its row it starts, metres; how long it is
    Ids side;                   // the group each guide is of: a side of the parting, a row, a tail
    const GroomCap *cap;        // the skin a head's hair grows from, or NULL
    GroomShapes stir;           // how each guide goes with each of the figure's face shapes: lashes with a lid
    RU32Opt tris;
    Floats free;                // the share of each guide's length from which on it hangs free of the head, 1 where none does
    bool swings; RSwing swing;
    V3 wind;
    bool float_;
    bool varied;                // its guides are not all as long: what is shorter waves and strays the less
    V3s tones, tips;            // each strand's own colour, linear, and that of its tip; empty where all are of the look's
    bool lone;                  // its strands are lines somebody drew, each by itself
    GroomRoots parts;           // the middle of each part long hair of a maker's own numbers falls into; its `wide` is how wide the part is, metres
    V3s own;                    // of each guide by a maker's own numbers: how much hair clumps there, how much it curls, how stiff it is; empty otherwise
    Floats waves;               // of each such guide how much hair makes one wave, metres; empty where that was not said
    bool has_room; Box3 room;   // the room in which it asked what else is there; none where it lies on what is worn
};

/// The guides in a pose: their points, what lies under them, and how each turned from rest at its root.
typedef struct { V3 c[3]; } V33;
LIST(V33, V33s);
typedef struct { size_t n; V3s at; V4s ground; Floats roof; V33s turn; V3s root; } GroomPosed;

// ---- style.c: the ready kinds of hair, and what a recipe makes of them
extern const char *const groom_HAIR[22], *const groom_OTHER[8], *const groom_PLACES[7];     // a head's hair, what else grows, parts of a head
extern const char *const groom_WORDS[23][2];                                                 // colours hair has by itself, and what each is
bool groom_style_of(const char *kind, RStyle *out);                                          // the usual of a kind; false: there is none
bool groom_usual(Mem *m, const char *kind, RGroomRecipe *out);
/// Its style on a head whose centimetre is so long.
RStyle groom_styled(const RGroomRecipe *r, float cm);
static inline bool groom_scalp(const RStyle *s) { return s->comb.is != COMB_DOWN && s->comb.is != COMB_BROW && s->comb.is != COMB_LASH; }
/// How much strands are drawn to the middle of their lock, a share of the way along it.
float groom_gathered(const RStyle *s, int size, float u);
V2 groom_across(const RStyle *s, float x, float left, float turn, float deep, float third, V3 lumps);
/// How many bytes the blank at `s` takes, 0 for none: as Rust's `trim` has it.
size_t groom_blank(const char *s, size_t n);
/// The colour of such a word; NULL, and why not.
const char *groom_color(Mem *m, const char *said, const char **why);
/// What is no one colour but two sorts of hair: the darker, and the share of white ones among it. false: it is one.
bool groom_mixed(const char *said, const char **color, float *share);
float groom_banded(const char *kind);                                                        // of a beast's hairs, a pale root and a dark tip
/// A material of a figure's paint as one colour (Coat::tone); false for none.
typedef struct { const void *of; bool (*tone)(const void *of, const char *mat, D3 *out); } GroomPaint;
/// All the hair of a figure: what was asked for, the brows, lashes and stubble its body has anyway, each in the colour its paint has for hair
/// where none was said. human: its body, or NULL.
RGroomRecipes groom_all_of(Mem *m, const RFigureRecipe *r, const HumanRecipe *human, GroomPaint paint);

// ---- strand.c
size_t groom_points(const Groom *g);                                                         // points a strand wants for its waves and curls to be round
/// The guides at rest (`moves` empty), or as the bones' moves carry them, its face in so much of each of its shapes; with so many points.
GroomPosed groom_posed(Mem *m, const Groom *g, Xfs moves, Floats amounts, size_t points, unsigned threads);
GroomStrands groom_strands(Mem *m, const Groom *g, const GroomPosed *p, size_t of, unsigned threads);        // every `of`-th from the first on
GroomStrands groom_some(Mem *m, const Groom *g, const GroomPosed *p, Ids picked, unsigned threads);
float groom_thin(const Groom *g);                                                            // how much each of its hairs is by itself
GroomTint groom_tint(const Groom *g, uint32_t i);
float groom_behind(const Groom *g, uint32_t i);
V3 groom_stir_by(const GroomStir *s, V3 root, V3 p);
/// Its strands and all a picture asks of them: `groom_tress` (look.h) hands them on.
GroomLines groom_lines(Mem *m, const Groom *g, Xfs moves, Floats amounts, size_t of, unsigned threads);
/// Where each strand grows and which way out, to ask a paint what colour it has there (`tone_at`), and with those colours. An empty list: its look's.
void groom_places(Mem *m, const Groom *g, V3s *at, V3s *up);
void groom_painted(Groom *g, V3s tones);
size_t groom_bytes(const Groom *g);
Box3 groom_bounds(const Groom *g);

// ---- grow.c
/// One groom made on a figure as it stands. bare: its skin whole, with what clothes hide. human: whose body it is, or NULL.
bool groom_grow(Mem *m, const RGroomRecipe *r, const Figure *f, const Figure *bare, const HumanRecipe *human, const GroomWith *with, Groom **out, const char **why);
/// How far each shape of a figure's face carries places on its skin or close to it: by its morphs, then by place.
typedef struct { V3s *p; size_t n, cap; } V3sList;
V3sList groom_shifts(Mem *m, const Figure *f, V3s at, unsigned threads);
/// A figure read back from its file, with the hair no file has: bones and face shapes may stand in another order there.
Grooms groom_kept(Mem *m, const Figure *f, const Figure *was, Grooms grooms);
