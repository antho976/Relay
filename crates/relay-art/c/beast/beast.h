// A beast made whole in one call, by the same means as a person is (c/human): bones, a skin over an anatomy, a head with lids, lips and
// teeth, weights, and shapes for its face; its wings, horns, claws, whiskers, mane and fur; and what paint and strands ask of its coat. The C
// of src/rig/beast, to the last bit. All of it is made in heights at the withers and brought to size at the end.
//
//   RBeastRecipe r; beast_of("wolf", &r);
//   Human out; if (!beast_make(&m, &r, more, threads, &out, &why)) ..
//
// `beast_make` makes anew each time: what was made before is kept by who asks (`human::kept`).
#pragma once
#include "human/human.h"
#include "human/rind.h"
#include "globe/globe.h"
#include "stuff/said.h"

// ---- kinds.c
/// Rows of so many numbers, and tables of them that nobody changes.
typedef struct { float c[2]; } Row2;
typedef struct { float c[4]; } Row4;
typedef struct { float c[5]; } Row5;
typedef struct { float c[6]; } Row6;
typedef struct { float c[7]; } Row7;
#define TABLE(T, Name) typedef struct { const T *p; size_t n; } Name
TABLE(Row2, Table2);
TABLE(V3, TableV3);
TABLE(Row4, Table4);
TABLE(Row5, Table5);
TABLE(Row6, Table6);
TABLE(Row7, Table7);
LIST(Row4, Row4s);
LIST(Row5, Row5s);
LIST(Row6, Row6s);

/// What it stands on. PAW: toes with pads and claws; TALON: three long toes spread out, the inner one's claw held up, and a small one behind;
/// HOOF: one; CLOVEN: two, side by side. `wide` the foot, `toe` how thick one is, `claw` how long.
/// PAD: a round sole with nails along its front (`toe` of them, `claw` how high); FIST: before, a hand that stands on the backs of its fingers,
/// behind, a foot whose great toe stands off; WEB: long toes in a fan, before four of them bare, behind five with skin between.
typedef enum { FOOT_PAW, FOOT_TALON, FOOT_HOOF, FOOT_CLOVEN, FOOT_PAD, FOOT_FIST, FOOT_WEB } FootIs;
typedef struct { FootIs is; float wide, toe, claw; } BeastFoot;
/// Before its hind legs it has two more to stand on, arms with hands off the ground, or wings alone.
typedef enum { STANDS_FOUR, STANDS_ARMS, STANDS_WINGS } BeastStands;
/// A muscle or a tendon that shows: a line in the side view, how wide it is and how far it stands out.
typedef struct { Table2 line; float wide, high; } BeastStrap;
TABLE(BeastStrap, TableStrap);
typedef struct { const char *name; Row2 at; } BackAt;
TABLE(BackAt, TableBack);
typedef struct { float at; V3 way; float long_; } Tine;
TABLE(Tine, TableTine);
/// Flesh that only some have, a hump, an udder, a dewlap: an egg at a place (ahead, up, out) of such half sizes, tipped nose down by so many degrees,
/// and melted in; or, with `raise`, no flesh of its own but the skin raised by so much (less than 0: a hollow). One off the middle has a twin.
/// lean: how much of it is gone from one that is starved, and comes to one that is fat.
typedef struct { V3 at, r; float tip, melt, raise, lean; } BeastLump;
TABLE(BeastLump, TableLump);
LIST(BeastLump, BeastLumps);
/// A horn on a head, in the head's own shares: its root (t, u, x), the way it goes and the way it bends (x, t, u), how long it is and half as
/// thick at its root. One off the middle has a twin. tines: how far along it each starts, the way it goes, how long beside the whole.
/// coil: a horn that goes on turning, by so many turns from `way` toward `bend`, tighter toward its tip, `bend`'s own x drawing it out as it goes; 0: none.
typedef struct { V3 root, way, bend; float long_, thick; TableTine tines; float coil; } BeastHorn;
TABLE(BeastHorn, TableHorn);
/// Spines along the back from the head to the tail's end: how many, how high, and how much of the way there they start and end.
typedef struct { size_t many; float high, from, to; } BeastCrest;
/// (ahead, up, out). tips: where each finger ends, the first the one that leads; flank: where the membrane leaves the body behind; half as
/// thick at the root, the elbow and the wrist, and a finger at its root.
typedef struct { V3 root, elbow, wrist, tips[4], flank; float thick[4]; } BeastWing;
/// A head, in shares of its length from the back of the skull to the nose: `t` along it, `u` over the line from the one to the other, `x` out.
typedef struct {
    float long_, down;              // in heights at the withers; how far the nose points down, in degrees
    Table5 rings;                   // t, top, bottom, half as wide, square
    V3 eye; float ball; V3 looks;   // (t, u), and how deep its middle lies in the skull's side, in half sizes of the ball; how far out and up it looks, and how far the lids' line rises outward
    V3 lids;                        // half as wide as the opening, how high over and under its line, in half sizes of the ball
    V3 ear; float ear_size[2]; V3 ear_way;      // its root; how long, how wide; how far out and back it leans, how far out it opens
    Table2 ear_shape;               // how wide the ear is along it, of its width
    float nose[4], nostril[4];      // (t, u), half as wide, half as high; (t, u, x, half size)
    Table2 lips; float hinge[2];    // the line between the lips, from the corner to the front; where the jaw turns
    Table7 lumps;                   // (t, u, x), half sizes, how far out
    float fang, whisk;              // none under 0.01, and its cheek teeth are then flat
    float bared;                    // how far its teeth stand out over its lips, of the skull's length; 0: they are shut behind them
    Table5 coat;                    // (t, u, x), how far round, how thick it stands
    TableV3 snout;                  // a nose that goes on as a trunk: (t, u, half as thick), from inside the head to its tip
    float ear_thin;                 // of how much the thickness of others' an ear is; 0: like others'
    float beard;                    // how long the hair under its chin hangs
} BeastSkull;
/// What covers it. COAT: hair, or scales on one with no ears; BARE: thick skin in wrinkles with hardly a hair; SLICK: thin wet skin; WOOL: a fleece that is
/// one body; PLATED: scales, and over its back rows of bony shields; SHELLED: scales, and over its body a shell.
typedef enum { HIDE_COAT, HIDE_BARE, HIDE_SLICK, HIDE_WOOL, HIDE_PLATED, HIDE_SHELLED } BeastCover;
/// A shell: its middle (ahead, up its rim), half as long, half as wide, how high its dome is, how deep the plate under it lies, how thick it is.
typedef struct { float ahead, up, long_, wide, high, deep, thick; } BeastShell;
typedef struct BeastKind BeastKind;
struct BeastKind {
    const char *name;
    double height;                  // metres at the withers
    BeastFoot foot;
    BeastStands stands;
    TableBack back;
    V3 fore[6], hind[5];            // shoulder blade, shoulder, elbow, wrist, knuckle, toe: (ahead, up, out); hip, stifle, hock, knuckle, toe
    TableV3 tail;                   // (ahead, up, half as thick)
    Table6 trunk;                   // (ahead, up, over, under, half as wide, square)
    Table4 neck;                    // (share from its first joint to the head, over, under, half as wide)
    Table5 fore_r, hind_r;          // (place, out, in, ahead, behind), from the shoulder; from the hip
    TableStrap straps;
    const BeastKind *flesh;         // whose muscles it has besides, laid by its own joints
    bool has_wing, has_crest;
    BeastWing wing;
    TableHorn horns;
    BeastCrest crest;
    Table5 coat;                    // fur: (ahead, up, out), how far round, how thick it stands
    float mane, brush, bushy, shows;        // shows: how much of its muscles the coat lets show
    BeastSkull skull;
    // ---- of the kinds of flock.c, wild.c and low.c only: none of it, 0, for the others
    TableLump lumps;
    const char *gait;               // whose way of going it has, by a word of `walk(gait=)` (motion/four.c); NULL: a dog's or a horse's
    BeastCover cover;
    BeastShell shell;               // of one that is SHELLED
    float tail_flat;                // how wide a tail is beside its height; 0: round
    float melt;                     // how softly its legs run into its body; 0: as the others' do
};
enum { BEAST_KINDS = 12, BEAST_MORE = 15, BEAST_ALL = BEAST_KINDS + BEAST_MORE, BEAST_BODY = 13, BEAST_SHAPES = 7 };
extern const BeastKind beast_KINDS[BEAST_KINDS];
extern const BeastKind beast_COW, beast_OX, beast_SHEEP, beast_RAM, beast_GOAT, beast_PIG;             // flock.c
extern const BeastKind beast_RABBIT, beast_FOX, beast_ELEPHANT, beast_CAMEL, beast_BACTRIAN;           // wild.c
extern const BeastKind beast_CROCODILE, beast_TURTLE, beast_FROG, beast_APE;                           // low.c
extern const BeastKind *const beast_EVERY[BEAST_ALL];
const BeastKind *beast_kind(Text name);                              // NULL for none

// ---- build.c
extern const BodySlider beast_BODY[BEAST_BODY];                      // its sliders, with what each may be
bool beast_of(const char *kind, RBeastRecipe *out);                  // a kind's usual body; false: there is no such kind
bool beast_has_mane(const RBeastRecipe *r);                          // hair that hangs: a mane, a tail of long hair
static inline bool beast_haired(const BeastKind *k) { return k->skull.ear_size[0] > 0.f && k->cover == HIDE_COAT; }      // whether a hair of its coat is seen for itself
bool beast_furred(const RBeastRecipe *r);                            // whether hair grows on it as strands once it is painted
bool beast_winged(const RBeastRecipe *r);
bool beast_bones(Mem *m, const RBeastRecipe *r, SkelBones *out, const char **why);

LIST(BackAt, BackAts);
typedef struct { V2s line; float wide, high; } PlanStrap;
LIST(PlanStrap, PlanStraps);
typedef struct { V3 at; float r, thick; } PlanCoat;
LIST(PlanCoat, PlanCoats);
/// A beast's own measures, all in heights at its withers, facing -y.
typedef struct {
    const BeastKind *kind;
    BeastFoot foot;
    BackAts back;
    V3 fore[6], hind[5];
    V3s tail;
    Row6s trunk;
    Row4s neck;
    Row5s fore_r, hind_r;
    PlanStraps straps;
    PlanCoats coat;
    bool strands, has_wing;         // strands: the skin lies under a long coat, not on top of it
    BeastWing wing;
    float mane, bushy;              // how long the mane is, how far the tail's hair stands out round it
    V3s brush;                      // where that goes on past the last bone of the tail
    float horns;
    BeastSkull skull;
    float long_, muscle, fat, old, young, claws, fur, ears, muzzle;     // long_: the head's length
    BeastLumps lumps;
} BeastPlan;
bool beast_plan(Mem *m, const RBeastRecipe *r, BeastPlan *out, const char **why);
BeastPlan beast_plan_as(Mem *m, const BeastKind *k, const RBeastRecipe *r);      // of a kind that is in no table; `r->kind` is not read
static inline bool plan_four(const BeastPlan *p) { return p->kind->stands == STANDS_FOUR; }
static inline bool plan_arms(const BeastPlan *p) { return p->kind->stands != STANDS_WINGS; }        // legs or arms before
static inline bool plan_flat(const BeastPlan *p) { return p->kind->hind[2].c[1] < 0.16f; }          // whether it stands on its heels behind, as a bear does
V3 beast_back(const BeastPlan *p, const char *bone);
SkelBones beast_plan_bones(Mem *m, const BeastPlan *p);              // in heights: the names that every four-legged clip knows
float beast_coat_at(const BeastPlan *p, V3 at, V3 q);                // how thick the coat stands at a place; `q` is that place in the head's own shares
float beast_parted(const BeastPlan *p, V3 at);                       // where the coat parts over a fold: 1 on its line
float beast_ruff(const BeastPlan *p, V3 q);
float beast_stuffed(const BeastPlan *p, V3 at, V3 q);                // how far the coat pushes the skin out

// ---- head.c
extern const char *const beast_SHAPES[BEAST_SHAPES];
typedef struct { BeastSkull of; V3 at, ahead, up; float long_, ears, young, muscle, muzzle; } BeastHead;
typedef struct { V3 c[3]; } Axes3;
typedef struct { float top, bottom, half; } HeadLine;
typedef struct { float much; V3 way; } EarRim;
BeastHead beast_head(const BeastPlan *p);
V3 beast_head_p(const BeastHead *h, float x, float t, float u);
V3 beast_head_way(const BeastHead *h, float x, float t, float u);    // the same way that a place in the head goes, not turned by where it is
V3 beast_of_place(const BeastHead *h, V3 p);                         // (x, t, u) of a place, as the kind's own table has them
float beast_side(const BeastHead *h, float t, float u);
V3 beast_eye(const BeastHead *h);
float beast_ball(const BeastHead *h);
Axes3 beast_eye_axes(const BeastHead *h);                            // along its lids to the outer corner, over it, and the way it looks
V3 beast_at_eye(const BeastHead *h, V3 p);
/// Its eye (c/globe) and where the left one stands, its head `size` times as large.
GlobeEye beast_globe(const BeastPlan *p, const BeastHead *h, float size);
GlobeStand beast_globe_at(const BeastHead *h, float size);
float beast_in_eye(const BeastHead *h, V3 p);                        // how far inside the opening between the lids; below zero outside
float beast_lips_at(const BeastHead *h, float t);
static inline float beast_corner(const BeastHead *h) { return AT(h->of.lips, 0).c[0]; }
static inline float beast_front(const BeastHead *h) { return AT(h->of.lips, h->of.lips.n - 1).c[0]; }
static inline V3 beast_hinge(const BeastHead *h) { return beast_head_p(h, 0.f, h->of.hinge[0], h->of.hinge[1]); }
HeadLine beast_outline(const BeastHead *h, float t);
static inline V3 beast_ear_root(const BeastHead *h) { return beast_head_p(h, h->of.ear.c[2], h->of.ear.c[0], h->of.ear.c[1]); }
static inline float beast_ear_long(const BeastHead *h) { return h->of.ear_size[0] * h->long_ * h->ears; }
Axes3 beast_ear_axes(const BeastHead *h);                            // along the ear, across it, and the way it opens
float beast_in_ear(const BeastHead *h, V3 p);
float beast_ear_deep(const BeastHead *h, V3 p);
float beast_ear_tuft(const BeastHead *h, V3 p);
EarRim beast_ear_rim(const BeastHead *h, V3 p);
float beast_up_ear(const BeastHead *h, V3 p);
float beast_of_jaw(const BeastHead *h, V3 p);                        // how much a place goes with the jaw
/// How a shape of the face moves a place. `lid`: for a point on a lid's edge, the place it goes with, else NULL.
V3 beast_moved(const BeastHead *h, const char *name, V3 p, const V3 *lid, float jaw, float ear);

// ---- coat.c: which way its hair or its scales lie, how long and how thick they are
/// The hair at a place, in metres. `way` lies in the skin; `long_` from root to tip; `thick` how far the coat stands out over the skin.
typedef struct { V3 way; float long_, thick; } BeastHair;
/// Where on a beast a place is: over: -1 under it, 1 on top, on a leg its inner side and its outer; down a leg: 0 at the elbow or the stifle,
/// 1 at the wrist or the hock, 2 at the knuckle, 3 at the toes, under 0 on the body; tail: 0 at its root, 1 at its tip, under 0 on the body;
/// along: from the nose on over the back, down the legs and the tail, in heights; head: 1 on it, 0 on the neck's middle and on.
typedef struct { float over, down, tail, along, head; } Whereabouts;
typedef struct { V3 way; Whereabouts at; } BeastLie;
/// Hair that hangs, where it grows, in metres. first: the way it leaves the skin; stiff: how far it goes before it falls; gap: how far it may
/// lie off what is under it; fall: which way it falls where it does not follow a tail.
typedef struct { float much, long_; V3 first; float stiff, gap; V3 fall; bool tail; } LongHair;
typedef struct { V3 from, to, off, over; Whereabouts at[2]; } HideLine;
LIST(HideLine, HideLines);
/// A place of a line, and which way is over it.
typedef struct { V3 at, over; } OverLine;
LIST(OverLine, OverLines);
/// size: metres at the withers; crest: what a mane grows along; worn: how much of a place in metres lies under a saddle, 0 to 1 (back.h), NULL for none.
typedef struct { BeastPlan plan; BeastHead head; float size; HideLines lines; OverLines crest; float (*worn)(const void *of, V3 p); const void *tack; } BeastHide;
bool beast_hide(Mem *m, const RBeastRecipe *r, BeastHide *out, const char **why);
float beast_fluff(const BeastHide *h, V3s at, Tris tris);            // how much of what lies under this skin is its coat
BeastLie beast_lie(const BeastHide *h, V3 q, V3 n);                  // `q` in heights at the withers, as in all that say `q`
BeastHair beast_hair(const BeastHide *h, V3 p, V3 n);                // `p` in metres
V3 beast_way(const BeastHide *h, V3 q, V3 n);
float beast_tuft(const BeastHide *h, V3 q);
float beast_long(const BeastHide *h, V3 p);
float beast_open(const BeastHide *h, V3 q);
float beast_close(const BeastHide *h, V3 q);
float beast_between(const BeastHide *h, V3 q);
Row2 beast_leather(const BeastHide *h, V3 q);                        // the leather of the nose and the edges of the lips
float beast_bare(const BeastHide *h, V3 p);
bool beast_hangs(const BeastHide *h, V3 p, LongHair *out);
V3 beast_falls(const BeastHide *h, V3 p, const LongHair *own);
float beast_scale(const BeastHide *h, V3 p);

// ---- strewn.c: places strewn evenly over a skin, each its own size from the next
typedef struct { V3 at, n, way; float size, own; } Spot;
LIST(Spot, Spots);
typedef struct { float size; V3 way; } StrewnLike;
typedef struct { StrewnLike (*at)(const void *of, V3 p, V3 n); const void *of; } StrewnAsk;
typedef struct { bool is; float long_, cell; Ids from, of; } StrewnLocks;
typedef struct { Spots spots; Map3 cells; Ids next; float cell; StrewnLocks locks; } Strewn;     // cells: the last spot put in each box, next: the one after it, after the last the first
/// Over these triangles, those `on` says 1 for (none said: all). Each is found from as far off as `reach` of its sizes.
Strewn strewn_over(Mem *m, V3s at, Tris tris, Flags on, StrewnAsk like, float reach, uint32_t seed, unsigned threads);
void strewn_as_locks(Mem *m, Strewn *s, float long_, unsigned threads);     // made ready to be asked for its locks of this length: the answers are the same
Row5 strewn_lock(const Strewn *s, V3 p, V3 n, float long_);         // how high the lock on top stands, where in it across and along, its number, its size
Row4 strewn_scale(const Strewn *s, V3 p, V3 n);

// ---- nap.c: short hair in a skin's own picture
typedef struct { V3 at, n, to, side; float wide, bow, own, clear; } NapHair;
LIST(NapHair, NapHairs);
/// Eight of the hairs of `of`, in its order: what tells which of them may lie at a place at all.
typedef struct { float at[3][8], to[3][8], side[3][8], far[8], reach[8]; } NapEight;
LIST(NapEight, NapEights);
typedef struct { NapHairs hairs; Ids from, of; float cell; NapEights eights; } Nap;
typedef struct { V3 way; float long_; } NapLike;
typedef struct { NapLike (*at)(const void *of, V3 p, V3 n); const void *of; } NapAsk;
Nap nap_over(Mem *m, V3s at, Tris tris, NapAsk like, Floats px, float fine, uint32_t seed, unsigned threads);
Row4 nap_on(const Nap *s, V3 p, V3 n);

// ---- beast.c
/// more: what a recipe adds to the body, melted into its skin.
bool beast_make(Mem *m, const RBeastRecipe *r, HumanMores more, unsigned threads, Human *out, const char **why);
/// Of a kind that is in no table, bare: no locks, no mane, no whiskers. For who goes on from it in clay (c/form).
bool beast_make_as(Mem *m, const BeastKind *kind, const RBeastRecipe *r, unsigned threads, Human *out, const char **why);
