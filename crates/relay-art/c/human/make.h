// What the files of c/human say to each other.
#pragma once
#include "human/human.h"

/// Pieces being laid down, those of the left side on both. joins: only those that are flesh of their own are asked for, and what is raised on
/// them is left out.
typedef struct { Mem *m; unsigned threads; Fleshes pieces; BodyPart part; bool joins; } BodyMake;
void body_put(BodyMake *b, FleshShape shape, FleshWhat what, bool both);
void body_egg(BodyMake *b, V3 at, V3 r, D3 rot, float melt, bool both);
void body_bar(BodyMake *b, V3 a, V3 to, float ra, float rb, float melt, bool both);
void body_raise(BodyMake *b, V3 at, V3 r, D3 rot, float h, bool both);
void body_ridge(BodyMake *b, const V3 *points, size_t n, float wide, float h, bool both);
V3 body_bone(SkelBones b, const char *name);
float body_scale(SkelBones b);                                      // the size a trunk's flesh is made at
V3 body_collar(SkelBones b, float t);                               // along the left collar bone of a modelled body, a little under its skin
Fleshes body_pieces_of(Mem *m, const HumanRecipe *h, SkelBones b, StandKept *kept, unsigned threads);        // kept: may be NULL (kept.h)
Fleshes body_pieces(Mem *m, const HumanRecipe *h, SkelBones b, unsigned threads);
bool body_moulded(const HumanRecipe *h);
/// A place found on the skin there is.
typedef struct { const FleshField *skin; float s; } OnBody;
static inline V3 on_body(const OnBody *o, V3 p) { return flesh_onto(o->skin, p, 0.002f * o->s, 0.03f * o->s, 6); }
/// Where a nail is: a place inside the digit under it, on to its edge, out of it, half its width and length.
typedef struct { V3 at, way, up; float wide, long_; } Nail;
typedef struct { Nail c[5]; } Nails;

static inline float easef(float x) { x = withinf(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }       // bust::ease
static inline float ease_mid(float x) { x = withinf(x + 0.5f, 0.f, 1.f); return x * x * (3.f - 2.f * x); }      // hand::ease
static inline V3 all3(float x) { return v3(x, x, x); }
#define HALF_ROOT 0.707106781186547524400844362104849039f

// ---- muscle.c
typedef struct { size_t n; float at[6][4]; float high; } MuscleLine;
extern const MuscleLine muscle_ARM[17], muscle_LEG[27];           // upper arm and forearm; thigh and shin
typedef struct { float s, cut, bone, heavy, lean, young, breast; } MuscleBuild;
void muscle_lay(BodyMake *b, const HumanRecipe *h, SkelBones bones, const MuscleBuild *k);
typedef struct { V3 a, b, c, front[2], out[2]; } LimbAxis;
LimbAxis muscle_axis(V3 a, V3 b, V3 c, V3 out);
V3 muscle_at(const LimbAxis *x, float t);
V3 muscle_way(const LimbAxis *x, float t, float degrees);
bool muscle_skin(const FleshField *f, V3 from, V3 way, float most, float *out);

// ---- hand.c
extern const char *const hand_NAMES[5];
typedef struct { V3 wrist, long_, side, up; float k; } HandFrame;
HandFrame hand_frame(SkelBones b);
V3 hand_place(const HandFrame *f, V3 p);
V3 hand_way(const HandFrame *f, V3 p);
void hand_joints(V3 wrist, V3 elbow, float k, V3 out[5][3]);
typedef struct { V3 at[4], nail; float thick; } Digit;
typedef struct { Digit c[5]; } Digits;
Digits hand_digits(const HumanRecipe *h, SkelBones b);
Nails hand_nails(const HumanRecipe *h, SkelBones b);
void hand_flesh(BodyMake *m, const HumanRecipe *h, SkelBones b, float girth);
void hand_shows(BodyMake *m, const HumanRecipe *h, SkelBones b, const OnBody *on);
typedef struct { HandFrame f; Digits d; const SkinStand *skin; } HandHolds;
typedef struct { float c[5][3]; } FingerShares;
HandHolds hand_holds(const HumanRecipe *h, SkelBones b, const FleshField *on);
FingerShares hand_held(const HandHolds *h, V3 p);

// ---- foot.c
typedef struct { V3 ankle; float k; V3 toes[5][4]; } FootFrame;
float foot_size(const HumanRecipe *h, SkelBones b, float s);
FootFrame foot_frame(Mem *m, const HumanRecipe *h, SkelBones b, float s, unsigned threads);
V3 foot_place(const FootFrame *f, V3 p);
Nails foot_nails(Mem *m, const HumanRecipe *h, SkelBones b, unsigned threads);
void foot_flesh(BodyMake *m, const HumanRecipe *h, SkelBones b, float s);
void foot_shows(BodyMake *m, const HumanRecipe *h, SkelBones b, float s, const OnBody *on);

// ---- mould.c
/// The skin laid on our bones: the left half, and where the file's toes came to lie.
typedef struct { V3s at; Quads faces; Flags fine; Sixes fingers; V3 toes[5][4]; } Mould;
Mould mould_new(Mem *m, const HumanRecipe *h, SkelBones b, unsigned threads);
Mould mould_rounder(Mem *m, const Mould *of);
const SkinStand *mould_stand(Mem *m, const HumanRecipe *h, SkelBones b, StandKept *kept, unsigned threads);

// ---- brute.c
typedef struct {
    float skull[4], brow[2], frown, jaw[3], bite[2], mouth, nose[4], bulb, small, eyes[2], tusk[4], forearm;
    float arm[2], leg[2], neck, hump, gut, slope;
} Brute;
const Brute *brute_of(const char *kind);                            // NULL for one that is none
V3 brute_press(const Brute *b, V3 p);                               // where a place of a person's head goes
bool brute_cm(const HumanRecipe *h, SkelBones b, float *out);
void brute_bones(const HumanRecipe *h, SkelBones b);
Fleshes sinew_pieces(Mem *m, const HumanRecipe *h, SkelBones b, const Brute *x, unsigned threads);

// ---- sinew.c
typedef struct { float d[9]; V3 at[9]; float s; } Spine;           // the line of a bent back
Spine spine_new(SkelBones b);
V3 spine_height(const Spine *o, float z);                           // its middle at a height

// ---- hang.c: which bones hold each point
SharesList hang_new(Mem *m, const FleshField *f, const HumanRecipe *h, SkelBones b, Words names, V3s points, Flags skull, unsigned threads);
extern const char *const hang_HAND[6];                              // a hand's bones, by how their names begin
void hang_even(Mem *m, SharesList hang, Tris tris, Words names, const char *const *bones, size_t many, int rounds, unsigned threads);
typedef struct { V3 at; float r, wide; } HangRound;
void hang_run_over(Mem *m, SharesList hang, V3s at, Tris tris, const HangRound *round, size_t n, unsigned threads);
