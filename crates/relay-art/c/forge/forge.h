// Hard things made as they are made: weapons, guns, armour of the head, fittings, boards, lamps and what holds one part to another
// (docs/ART.md, "Hard things"). The C of src/forge.
//
// What a recipe says of one is an RForged of recipe/recipe.h: a thing, and which of its stuffs. `forge_make` gives that part's mesh.
//
// Handed in, `ForgeNeeds`: how letters are written (`forge_written` of forge/write.h does it with c/model, whose header cannot stand
// beside recipe.h).
#pragma once
#include "mesh/mesh.h"
#include "recipe/recipe.h"

LIST(D2s, ForgeLoops);
typedef struct { D2s outer; ForgeLoops holes; } ForgeLetter;                // as c/model's Letter
LIST(ForgeLetter, ForgeLetters);

struct ForgeNeeds {
    unsigned threads;
    void *of;
    /// A text's outlines, capitals `size` high, about x = 0; what is wrong in words, or NULL.
    const char *(*written)(void *of, Mem *m, const char *text, double size, const char *font, double spacing, double align, double wide, void *out);      // a ForgeLetters
};
typedef struct ForgeNeeds ForgeNeeds;

typedef struct { uint8_t part; const char *name; } ForgeMat;
LIST(ForgeMat, ForgeMats);
/// A thing's stuffs, those there is anything of, each by its number.
ForgeMats forge_mats(Mem *m, const RForgedThing *t);
/// What it is called where it hangs from a belt; NULL if it does not.
const char *forge_hangs(const RForgedThing *t);
const char *forge_make(Mem *m, const RForged *f, const ForgeNeeds *by, Mesh *out);

/// A wire or a strap and its two ends, on what they are fastened to; what holds `a` to `b`. Those meshes are handed in, as they are in
/// the Rust's `model::work`.
const char *forge_tied(Mem *m, const RTie *t, const Mesh *on, const ForgeNeeds *by, Mesh *out);
const char *forge_fastened(Mem *m, const RFasten *f, const Mesh *a, const Mesh *b, const ForgeNeeds *by, Mesh *out);

// ---- a weapon with a haft, a string or a strap: what its moving parts are and where hands hold it
typedef struct { const char *name, *on; V3 at; } ArmJoint;                  // where a moving part turns, and what it hangs on
typedef struct { const char *name, *on; V3 at, rot; } ArmPoint;             // where a hand holds, an arrow lies, it strikes; `rot`: a hand's, whose bar is along z
typedef struct { double t; const char *part; V3 by; } ArmTurn;              // when, which part, how far it is turned about the model's axes
LIST(ArmTurn, ArmTurns);
typedef struct { const char *name; double seconds; ArmTurns turns, slides; double fps; } ArmMotion;     // `slides`: those that move a part along instead; `fps` 0: the usual 30
typedef struct { const char *mat; V3 at, way; } ArmLies;
LIST(ArmJoint, ArmJoints);
LIST(ArmPoint, ArmPoints);
LIST(ArmMotion, ArmMotions);
LIST(ArmLies, ArmLiesAll);
LIST(const char *, ArmWords);
/// `bends`: stuffs bent by the bones nearest each point; `lies`: stuffs that are painted by where on them a place is, from where and which way.
/// `on`: the moving parts that have anything of their own, one name for each stuff they have.
typedef struct { ArmJoints joints; ArmPoints points; ArmMotions motions; ArmWords bends, on; ArmLiesAll lies; } ForgeWeapon;
/// `light`: drawn as lightly as may be, to know what it has.
const char *forge_weapon(Mem *m, const RArm *a, bool light, ForgeWeapon *out);

// ---- a gun that moves
/// Its bones, each moving part's and then the places it is held by as sockets; its clips, of "fire", "reload" and "inspect"; the boxes a
/// game bumps into; the materials it is painted with and its pictures, `size` pixels a side or 0 for what suits it. `joint`: the bone that
/// a part of its stuff goes with.
typedef struct { const char *joint, *mat; uint8_t part; } ForgeStuff;
LIST(ForgeStuff, ForgeStuffs);
RBoneRecipes forge_gun_bones(Mem *m, const RGun *g, RSpan span);
ForgeStuffs forge_gun_stuffs(Mem *m, const RGun *g);
RClipRecipe forge_gun_clip(Mem *m, const RGun *g, const char *which, RSpan span);
RHullBoxs forge_gun_hulls(Mem *m, const RGun *g);
/// A place of it by its name (`grip_off`, `muzzle`, `aim`, or `butt`: what goes to the shoulder), from where the right hand closes. False: it has none.
bool forge_gun_spot(Mem *m, const RGun *g, const char *name, D3 *out, const char **bone);
RTextMats forge_gun_paint(Mem *m, const RGun *g);
RTexture forge_gun_texture(Mem *m, const RGun *g, uint32_t size, RSpan span);
/// For the test: one of the above as the Rust prints it: a clip for 0 to 2, the pictures for 3, bones, boxes and stuffs for 4.
Text forge_gun_told(Mem *m, const RForgedThing *t, int which);

// ---- like.c: what a shape of a recipe is of all this, wherever it was moved to
const RForged *forge_of(const RShape *s);                                   // NULL: it is not forged
const RTie *forge_tie(const RShape *s);                                     // a wire or a strap fastened to something
bool forge_strapped(const RShape *s);                                       // a part of a strap and the like, which comes with stuffs nobody asked for by name
/// Handed in: what a robot's piece is like, mech::paint::plain of its stuff; NULL where there is no robot.
typedef const char *ForgeRobotLike(const RRobotPiece *p);
/// What a part of one is like when its recipe says nothing of its stuff; NULL when it is none of these.
const char *forge_like(Mem *m, const RShape *s, ForgeRobotLike *robot);
bool spare_wanted(const RFigureRecipe *r);                                  // whether a figure is made lightly: one with pictures, unless it asks for all of it
bool spare_is(const RShape *s);                                             // whether a shape is thinned
bool spare_thins(Mem *m, const RShape *s, ForgeRobotLike *robot);           // whether its triangles may go at all: a pane shows every one that is gone
bool spare_lies(Mem *m, const RShape *s, ForgeRobotLike *robot);            // whether it may be in the pictures of what it lies on
float spare_hair(Mem *m, const RShape *s, ForgeRobotLike *robot);           // how far its few triangles may lie from the whole

// ---- loose.c: what is laid on another thing with nothing to hold it
typedef struct { const char *check, *message, *fix; size_t face; } ForgeLook;       // `face`: one of the part's; SIZE_MAX when there is none
LIST(ForgeLook, ForgeLooks);
ForgeLooks unheld_looks(Mem *m, const Mesh *of, const RParts *parts, unsigned threads);

// ---- what a recipe's calls ask before they make a thing (c/call/forge.c, arms.c, guns.c)
D3s tie_hung(Mem *m, D3s pts, double sag);                                  // the same line, hanging by its ends
/// What each part of what is tied to something is of; NULL where it has none.
size_t tie_names(const RLine *l, const char *out[4]);
/// All the parts of a strap, a cord or a wrap that lies on something, `has`: those there is anything of. They are found together: once for them all.
const char *tie_laid(Mem *m, const RLine *l, const Mesh *on, unsigned threads, Mesh out[4], bool has[4]);
extern const char *const LATCH_KINDS[9];                                        // the buckles there are, by name

RHornBlade thorn_new(Text kind, double length);                              // a blade of a kind as it usually is
double carve_usual(Text kind, double size);                                 // how far a carving stands out
/// A weapon of a kind as it usually is; false when there is none of that name. The names of its kinds, `also` what else they are called.
bool forge_arm(Mem *m, const char *weapon, Text kind, RArm *out);
ArmWords forge_arm_kinds(Mem *m, const char *weapon, bool also);
/// The `i`th number it may be told and its limits, the `i`th word and what it may be; false past the last.
typedef struct { const char *name; double lo, hi; } ForgeNum;
bool forge_arm_num(const char *weapon, size_t i, ForgeNum *out);
const char *forge_arm_word(const char *weapon, size_t i, const char *const **all, size_t *n);
/// What a weapon is painted with (star_arms.rs, `painted`). `trim`: which of FORGE_TRIMS; `kind`: of wood; `field`, `second`: a shield's.
enum { FORGE_N_TRIMS = 7 };
extern const char *const forge_trims[FORGE_N_TRIMS];
typedef struct { double wear, dirt, age; uint32_t seed; RD3Opt wood; RTextOpt kind; RD3Opt leather; size_t trim; RD3Opt color, second; Text field; RTextOpt engrave; } ForgePaints;
bool forge_arm_paint(Mem *m, const RArm *a, const char *mat, const ForgePaints *p, RLayers *out);      // false: that stuff is no picture
Text forge_real(Mem *m, double x);                                          // a number as `{}` writes it
/// Of helm.h and hat.c: the kinds, a helmet's plates in the order they go on and whether one turns; whether a hat has a band, a cord or a
/// bound edge, whether it is of metal round the brow and open above, and the words that say something of a kind.
extern const char *const HELM_KINDS[6], *const HAT_KINDS[12];
size_t helm_plates(const char *kind, const char *out[4]);
bool helm_turns(const char *kind, const char *plate);
bool hat_trimmed(const RHat *h), hat_open(Text kind), hat_takes(Text kind, const char *word);
