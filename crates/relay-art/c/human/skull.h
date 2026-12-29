// Heads as people have them: a few thousand points that went through the scans of many real heads, and the ways those differ from each
// other (ICT-FaceKit's light model, MIT; assets/scan). Who somebody is, is how far they go along each of those ways; a slider goes the way
// real faces do that have more of it. What no scan has, a child, great age, a pointed ear, is laid on it as the cage of bust.h does it. The
// C of src/rig/human/scan.rs, and of what stuff/growth.h leaves out of growth.rs.
//
// What every head is made from, the cage, the scans and the trees over them, is worked out once: `skull_lore` makes it in the caller's own
// Mem (the Rust keeps it for the whole program), and it is handed along from there, read by as many threads as like to. Unless said
// otherwise places are on the usual head, in its centimetres.
#pragma once
#include "human/bust.h"
#include "stuff/growth.h"

/// A place by three points and their shares.
typedef struct { Tri v; V3 by; } Carried;
LIST(Carried, Carrieds);
/// A slider with a number for each way people differ, or a face's shape with how far each point goes.
typedef struct { char name[17]; Floats by; } ScanWay;
typedef struct { char name[17]; V3s by; } ScanShape;
LIST(ScanWay, ScanWays);
LIST(ScanShape, ScanShapes);
LIST(V3s, V3Lists);
typedef struct { float c[4]; } ScanEye;
LIST(ScanEye, ScanEyes);
/// Something beside the skin: teeth, gums, a tongue; their left half.
typedef struct { char name[17]; Ids from, v; V3s at; V3Lists ids; } ScanExtra;
LIST(ScanExtra, ScanExtras);
typedef struct {
    BustBase base;
    V3Lists ids;                // for each way people differ, how far each point goes for one standard deviation of it
    ScanShapes shapes;
    ScanWays ways;              // for each slider, how far along each way it goes
    ScanEyes eye;                  // the ball's middle and size, and what each way does to them
    float jaw[3];               // how far the jaw turns, and about what: back and up
    ScanExtras extra;
    Flags lid, lip, upper, is;  // loops round the eye from the opening out, and round the mouth from its inside out; which lip; what it is
    Carrieds carry;             // where each point is on the cage's finest net
    Ids beside_from, beside;    // the points beside each point
    Floats own;                 // how much of the head a point is: 1, and 0 down the neck, which is the body's
    V3s aged;                   // how far each point goes as somebody ages, whole at seventy-five
    Ids hung;                   // of a point down the neck, the one on the jaw's edge or under the skull that it hangs from
    V3 ear;                     // an ear's middle height, its top, and how far back that is
} Scan;
typedef struct HeadLore {
    BustBase base;
    GrowthGround *ground;       // where hair grows on it
    Scan scan;
    V3s usual;                  // the usual head as the cage has it, at its finest points
    BustEye usual_eye;
    Tris find;                  // the scans' usual head, to find a place on
    Bvh find_tree;
} HeadLore;
const HeadLore *skull_lore(Mem *m, unsigned threads);

#define SKULL_IRIS 0.405f                                           /* how far round the ball the iris reaches */
Carried skull_shares(V3 p, Tri v, V3s at);                          // how much of each corner of a triangle a place on it is
static inline V3 skull_carried(const Carried *c, V3s at) { V3 s = {{0}}; for (int k = 0; k < 3; k++) s = add(s, mul(AT(at, c->v.v[k]), c->by.c[k])); return s; }
float skull_read(const V2 *l, size_t n, float x);                   // the height of a line given by points in order, over a place across
V2s skull_level(Mem *m, V2s l);                                     // such a line put in order, and of places as near as nothing the first alone
bool skull_scanned(const HumanRecipe *h);                           // whether somebody's head is made from the scans
static inline const BustBase *skull_base(const HeadLore *l, const HumanRecipe *h) { return skull_scanned(h) ? &l->scan.base : &l->base; }
float skull_years(double age);                                      // how far the years have come that change a face's shape
BustHead skull_head(Mem *m, const HeadLore *l, const HumanRecipe *h, const BustLike *like, unsigned threads);
void skull_soften(const HeadLore *l, V3s was, V3s on, int times);   // what was done to the ears comes to neighbours alike
float skull_round(float a);                                         // how far the ball's skin is from its middle, so far round from its front
float skull_over_lips(const HeadLore *l, size_t i, bool *upper);
void skull_lie(const HeadLore *l, BustHead *h);                     // the lids lie on the ball
void skull_at_ease(const HeadLore *l, BustHead *h, const HumanRecipe *who);
V3s skull_feel(Mem *m, const HeadLore *l, const BustHead *h, const char *name);
typedef struct { Rind c[4], tongue; V3s usual; } SkullMouth;        // the upper teeth, the lower, the upper gum, the tongue in the lower one: left halves; of one seen close a tongue by itself, and where each of its points is on the usual head
/// Of about so many triangles each; carried to `at` with `cm` for a centimetre.
SkullMouth skull_mouth(Mem *m, const HeadLore *l, const HumanRecipe *h, const BustLike *like, V3 at, float cm, const size_t many[4]);
Carried skull_find(const HeadLore *l, V3 q);                        // a place of the usual head of the cage, found on the scans
V3 skull_there(const HeadLore *l, V3s on, V3 q);                    // where that is on somebody's head, its finest points given

// ---- lash.c: brows as one's person has them, and lashes
typedef struct { int k; float t; } BrowLie;                         // which loop round the socket, and how far from the lower to the upper
typedef struct { BrowLie c[5]; } BrowLies;
BrowLies lash_brow_lies(float masc);
float lash_brow_full(const HumanRecipe *h);                         // how full somebody's are beside another's, 1 being usual
float lash_brow_of(const HumanRecipe *h);                           // whose somebody has, 0 a woman's thin arch and 1 a man's
/// Lashes along the rims of a left eye's lids; with: the place on the lid each point goes with.
Rind lash_grown(Mem *m, V3s up, V3s low, V3 mid, float cm, float masc, uint32_t seed, float fine, V3s *with);
Rind lash_caruncle(Mem *m, V3 corner, V3 mid, float cm, float fine);        // the small pink flesh in the inner corner of the left eye
