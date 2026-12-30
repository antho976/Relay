// One eye, of a person or a beast: a white with veins, an iris sunk under a clear cornea that bulges, its pupil round, slit or level. Its shape is two
// meshes, what is painted (`globe_ball`) and what is clear (`globe_clear`); its paint is asked place by place (`globe_look`), so that a recipe's sheet, a
// figure's are one eye. All lengths but `r` are in radii of the ball. In its own axes x is to its side, y up, z the
// way it looks.
#pragma once
#include "tex/vec.h"

typedef enum { GLOBE_ROUND, GLOBE_SLIT, GLOBE_LEVEL } GlobePupil;
/// `apex`: how far before the ball's middle the cornea's top is; `curve`: the radius it is bent by there; `wide`, `high`: the iris as it is seen from
/// ahead, half of it across and up; `deep`: from the cornea's top back to the iris's middle. `open`: the pupil's half length as a share of the iris's;
/// `narrow`: how wide it is for its length. `ring`: how dark the iris's edge is, `crypts`, `collar`: how strong its pits and the frill round its pupil are,
/// `threads`: how many go round it; `white`, `far`: the white beside the iris and at the corners; `soft`: over how much of the iris's radius the one becomes the other;
/// `back`: what the tapetum behind the pupil sends back the way it came, none in a man.
typedef struct {
    float r, apex, curve, wide, high, deep;
    GlobePupil pupil;
    float open, narrow;
    V3 color, inner, white, far;
    float ring, crypts, collar, threads, veins, soft;
    V3 back;
    uint32_t seed;
} GlobeEye;
/// Where its middle is and its axes, each one long: across, up, and the way it looks. Those of the other of a pair are a mirror's.
typedef struct { V3 at, axes[3]; } GlobeStand;
GlobeStand globe_stand(V3 at, V3 look, V3 up, float turn);
GlobeStand globe_other(const GlobeStand *of);
enum { GLOBE_KINDS = 26 };
/// A kind's name, and in millimetres what was measured of its eye. `sure`: published for that animal; else near one that was.
typedef struct { const char *name; float ball, apex, curve, wide, high, deep; bool sure; } GlobeKind;
extern const GlobeKind globe_kinds[GLOBE_KINDS];
/// As that kind has it, at its true size; false: there is none of that name.
bool globe_kind(const char *name, GlobeEye *out);
/// That of a beast by the name a recipe calls it: a boar has a pig's, a panther (a large "cat") a lion's; one of none here a dog's. `height`: metres to its back.
/// Answers the kind's own name.
const char *globe_beast(const char *name, float height, GlobeEye *out);
/// What the clear skin over it is called: `Cornea`, and the kind behind that where it shines at night, each kind otherwise. Whoever draws takes a glass
/// with this word in its name for the clear of an eye (render/material.h).
#define GLOBE_CLEAR "Cornea"
typedef struct { char c[32]; } GlobeName;
/// Whether that is what a material is called.
static inline bool globe_is_clear(const char *mat) { return !strncmp(mat, GLOBE_CLEAR, sizeof GLOBE_CLEAR - 1); }
GlobeName globe_clear_name(const GlobeEye *e, const char *kind);
/// Its iris in another colour, which takes the ring round the pupil along.
void globe_dye(GlobeEye *e, V3 color);
/// Laid in a ball of `r` with an iris `wide` of it (0: its own) and a cornea that stands no further out than `apex`.
void globe_fit(GlobeEye *e, float r, float wide, float apex);
/// NULL, or what of it cannot be: said in the words of the call.
const char *globe_wrong_with(const GlobeEye *e);
/// How far the clear skin is from the ball's middle, `a` round from ahead and `turn` round that, in radii.
float globe_out(const GlobeEye *e, float a, float turn);
/// How far round from ahead the iris ends, that way.
float globe_edge(const GlobeEye *e, float turn);
/// How far ahead the iris lies, `q` (0 to 1) of the way from its middle to its edge.
float globe_iris(const GlobeEye *e, float q, float turn);
/// Its pupil's edge that way, as a share of the iris there.
float globe_pupil(const GlobeEye *e, float turn);
/// Where the iris's middle seems to lie to one who looks straight in, and how much larger it seems: light bent once, by `ior`.
void globe_seems(const GlobeEye *e, float ior, float *deep, float *larger);

#define GLOBE_IOR 1.336f           /* of what fills it: aqueous humour, the cornea taken with it */
/// How it is there; `rise` in radii. `pupil`: 1 where it is the pupil, which paint says as metal: bare black that nothing else of an eye is.
typedef struct { V3 color; float rough, pupil, rise; } GlobeLook;
GlobeLook globe_look(const GlobeEye *e, V3 at);

/// A place of an eye told by two marks of the mesh, 0 to 1 each, that go with it wherever it is put: how far round from ahead, across and up. `globe_mark`
/// says them of a place in radii, `globe_marked` a place of them.
extern const char *const globe_MARKS[2];
V2 globe_mark(V3 at);
V3 globe_marked(float across, float up);
GlobeLook globe_seen(const GlobeEye *e, const GlobeStand *s, V3 p);      // the same of a place in the model

/// The two, in the eye's own axes and in metres, `round` triangles about it (8 to 256, a multiple of four); of 24 and fewer with fewer rows. `uv`: one a point, the iris in the picture's middle.
typedef struct { V3s at; Tris tris; V2s uv; } GlobeMesh;
GlobeMesh globe_ball(Mem *m, const GlobeEye *e, uint32_t round);
GlobeMesh globe_clear(Mem *m, const GlobeEye *e, uint32_t round);
void globe_put(GlobeMesh *g, const GlobeStand *s);                      // where it stands; its faces turned over where that mirrors
