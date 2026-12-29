// Forms to begin from in clay: whole animals, birds and fish, a person, a head, a hand, a foot, a skull, each closed, in a stance, with the places
// on it told by name. Beasts and people are those of c/beast and c/human, bare, with their eyes, claws and horns; birds, fish and skulls are put
// together here. What comes out is the steps of a clay (clay/clay.h, whose words these are; it does not go with the recipe's), so whatever is
// done to clay goes on from there.
//
//   RoughAsk ask = {.kind = "hound", .pose = "sit", .height = 0.7f};
//   RoughSteps steps = {0}; if (!rough_steps(&m, &ask, threads, &steps, &why)) ..
//   RoughSpots spots = {0}; if (!rough_spots(&m, &ask, &spots, &why)) ..        // without making it: at once
//
// Metres, Z up, facing -Y, its left at +X, on the floor at z = 0.
#pragma once
#include "mesh/mesh.h"

typedef enum { ROUGH_BALL, ROUGH_LIMB, ROUGH_FLAP, ROUGH_LINE, ROUGH_BODY } RoughIs;
/// As ClayStep has them. keep: only what is in it stays; cut: it is taken away; thick: a flap's; wide, high: a line's, everywhere alike.
typedef struct { RoughIs is; bool keep, cut; float join; V3s at, by, more; V3 ways[3]; float thick, wide, high; const Mesh *body; const char *mark; float fine; bool alone; } RoughStep;       // fine: the narrowest there is in it, 0 for no more than usual; alone: only there when the form is had by itself, not set into something
LIST(RoughStep, RoughSteps);

typedef struct { const char *name; float v; } RoughSet;
LIST(RoughSet, RoughSets);
typedef struct { const char *bone; V3 by; } RoughTurn;                      // degrees about x, y, z, with all that hangs on it
LIST(RoughTurn, RoughTurns);
/// part: "" for all of it. height: 0 for the kind's own. jaw: how far open, 0 to 1. like: a person in words, "" for none.
typedef struct { V3 at, to; } RoughPull;                                     // on the finished form, metres
LIST(RoughPull, RoughPulls);
/// `pulls`: places drawn to others at the end, all else with them the less the farther off, nothing at three times `reach`. `free`: its feet stand where its turns bring them, not on z = 0.
typedef struct { const char *kind, *part, *pose, *like; float height, jaw; RoughSets sets; RoughTurns turns; uint32_t seed; RoughPulls pulls; float reach; bool free; V3s pts; V3 up; float size; bool laid; } RoughAsk;
/// Of a part that is set into something (parts.c): `pts`, where its joints are, or its beginning and its end; `up`, which way over it is; `size`, how large, 0 as those say; `laid`: one that lies on the skin in its own ways, for clay to lay there.
/// `bone`: the one it goes with; NULL where a form has none.
typedef struct { const char *name; V3 at; const char *bone; } RoughSpot;
LIST(RoughSpot, RoughSpots);
/// A slider and what it may be; `usual` is this kind's.
typedef struct { const char *name; float least, most, usual; } RoughSlider;
LIST(RoughSlider, RoughSliders);

LIST(const char *, RoughNames);
/// The name nearest to a misspelt one, as NearAsk has it.
typedef struct { void *of; const char *(*near)(void *of, const char *name, const char *const *names, size_t n); } RoughNear;

extern const char *const rough_KINDS[];
extern const size_t rough_MANY;
bool rough_is(const char *kind);
RoughSliders rough_sliders(Mem *m, const char *kind);
RoughNames rough_poses(Mem *m, const char *kind);
RoughNames rough_parts(Mem *m, const char *kind);                                // but for ""
RoughSliders rough_sliders_of(Mem *m, const char *kind, const char *part);
bool rough_set_in(const char *kind, const char *part);                             // whether this part is one of parts.c, made to be set into something
bool rough_on_skin(const char *part);                                             // it lies on the skin there is: an eye, an ear
size_t rough_joints(const char *part, size_t *most_);                            // how many places one that does not goes by, at the least
float rough_melts(const char *part);                                            // over how wide one that is a body of its own runs into what is there, beside the way from its first place to its last
float rough_wide(const char *kind, const char *part);                             // how large one on the skin is beside the way from it to where it looks: of an eye, to the nose
RoughNames rough_bones(Mem *m, const char *kind);                                // what `turns` may name
bool rough_like(Mem *m, const char *like, RoughNear near, const char **why);  // whether these words say somebody
bool rough_spots(Mem *m, const RoughAsk *a, RoughSpots *out, const char **why);
bool rough_steps(Mem *m, const RoughAsk *a, unsigned threads, RoughSteps *out, const char **why);

// ---- a form as a photograph has it (fit.c)
/// A photograph's camera: p is at x = c[0] + f * dot(p - from, right) / dot(from - p, back), y = c[1] - f * dot(p - from, up) / dot(from - p, back). `away`: how far off the thing's middle is.
typedef struct { const char *name; D3 right, up, back, from; double f, c[2], away; } RoughEye;
LIST(RoughEye, RoughEyes);
typedef struct { const char *name; size_t eye; double at[2]; } RoughSeen;       // a named place, in that photograph's pixels
LIST(RoughSeen, RoughSeens);
/// How far a place was from its pixel before the pull, and after it; metres: that at the thing. `odd`: read wrong, as the rest has it, and not pulled to; `by`: where the rest has it.
typedef struct { size_t seen; double px, metres, left, by[2]; bool odd; } RoughOff;
LIST(RoughOff, RoughOffs);
/// `ask`: the form that fits, with a height, sliders, turns and pulls; `turn` and `at`: how it lies in the photographs' metres, turned first. `offs`: worst first, the odd ones before all.
/// `mean`: pixels, of those that are not odd. `far`: places named on the side that no photograph shows. `alike`: stances that come about as near. `lifted`: feet that the stance has on the floor and these points do not.
typedef struct { const char *bone; double degrees; const char *by[2]; } RoughStrain;      // bent far from the stance, by the places next to it; NULL: none
LIST(RoughStrain, RoughStrains);
typedef struct { RoughAsk ask; D3 turn, at; RoughOffs offs; double mean, metres; RoughNames far, alike, lifted; RoughStrains strained; } RoughFit;
enum { ROUGH_FEWEST = 4 };                                                     // places that a fit takes
/// `a`: what is said of it is kept: sliders, turns to begin from. `poses`: any of its stances may be it, the nearest is taken.
bool rough_fit(Mem *m, const RoughAsk *a, bool poses, const RoughEyes *eyes, const RoughSeens *seen, unsigned threads, RoughFit *out, const char **why);

// ---- a person's bones one by one (bones.c), for a skeleton that moves
/// `part` of the form "skeleton", with _l or _r after it where it is `sided`; `bone`: what it goes with; `from`, `to`: the joints it is long between, the first
/// where its (0, 0, 0) is; tris: what it wants in a game. A finger's bones have no joints of their own: they lie from (0, 0, 0) down by ROUGH_ROD.
typedef struct { const char *part, *bone, *from, *to; bool sided; uint32_t tris; } RoughBone;
#define ROUGH_ROD 0.030f
const RoughBone *rough_bone(size_t i);                                        // NULL past the last
V3 rough_joint(const char *name);                                            // of the body they were made for, 1.75 m tall: "calf_l"
