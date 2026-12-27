// What is put right as a dressed body moves: arms beside a wide one (girth.rs), what keeps hair out of a face (veil.rs), the inner side of
// cloth and of plates (lining.rs), and cloth that comes apart (tear.rs). src/rig in C, to the last bit.
#pragma once
#include "dress/dress.h"

// ---- girth.c
enum { GIRTH_ROUND = 24 };
typedef struct { float c[GIRTH_ROUND]; } GirthRow;
LIST(GirthRow, GirthRows);
/// How far out a trunk stands all round, at heights `step` apart, at rest and seen from a bone of it; y: the middle, front to back.
typedef struct { size_t bone; float low, step, y; GirthRows out; } GirthHalf;
struct Girth { GirthHalf half[2]; float size; };             // that of the hips and that of the chest
/// Of a body that is wide, or of one whose skirt is; false where arms hang free as they are.
bool hoop_needed(Mem *m, const Figure *f, bool wide, struct Girth *out);
/// Turns each upper arm of a clip out until its elbow, forearm and hand are clear, evenly over the frames about it. The poses are changed.
void hoop_clear(Mem *m, const Figure *f, Clip *c);
/// What c/fig calls them until it says hoop_ too: girth_ is c/forge's word.
#define girth_needed hoop_needed
#define girth_clear hoop_clear

// ---- veil.c
/// The wall with that before the face of `f`, for hair to swing on; as it was for one who has no such head.
Figure veil_guarded(Mem *m, Figure wall, const Figure *f);

// ---- lining.c
bool lining_all(const Figure *f, const char *mat);           // whether all the cloth there is of a material has a lining (`lined`)
Ids lining_out(Mem *m, const Figure *f, V3s at, unsigned threads);        // the faces of a lining outside of their own garment, in order
/// A figure as a clip has it, those faces drawn together to nothing.
Mesh lining_posed(Mem *m, const Figure *f, Pose pose, Floats amounts, unsigned threads);
/// Lays the inner side of plates, shoes and gloves back under their outer one where thinning drew the two through each other. `whole`: the
/// mesh as it was before, `was`: which of its points each is; `shod`: parts from and to that are shoes and gloves; `poses`: where the points of
/// `whole` are as it moves; `k`: how large the body is.
void lining_under(Mem *m, Mesh *mesh, const Mesh *whole, Ids was, const uint32_t shod[2], const V3s *poses, size_t many, float k, unsigned threads);

// ---- tear.c
/// Where a garment comes apart in a clip: the widest it parts, millimetres; the most of it one sees at once, square centimetres; where it is.
typedef struct { const char *garment; float mm, cm2, time; const char *bone; V3 at; } Tear;
LIST(Tear, Tears);
typedef struct { uint32_t face; float area; } SeenFace;
LIST(SeenFace, SeenFaces);
/// The figure looked at from all sides one looks from (look.rs, handed in): `shown` answers the faces that show from side `side` with the
/// points `at`, and is asked from several threads. `has` false: it wears nothing one can look at.
typedef struct { const void *of; bool has; size_t sides; SeenFaces (*shown)(const void *of, Mem *m, V3s at, size_t side); } TearLook;
Tears tear_of(Mem *m, const Figure *f, const Clip *c, const TearLook *look, unsigned threads);     // worst first
/// Where the edges of a garment's pieces that are sewn together lie apart: a way through the cloth that is no hem of it.
V3s tear_gaps(Mem *m, V3s at, Tris tris, V3s hems, float near);
