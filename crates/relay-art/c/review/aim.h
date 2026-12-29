// Finding the camera a reference was seen from: many small silhouettes of the model tried against the reference's own, coarse to fine, and
// the few that fit about as well told apart by what is inside them (a body seen from behind has the outline it has from the front,
// mirrored). The C of src/review/aim.rs.
#pragma once
#include "review/cut.h"
#include "review/see.h"

/// A camera on a picture: which way it looks; `deep`: the body's reach over how far off it is (0.02 is flat, 0.5 a phone held close);
/// `size`: pixels a metre is at the body's middle, on a picture one unit high; `at`: the picture's middle from the body's, in metres
/// across and up.
typedef struct { float turn, tilt, roll, deep, size, at[2]; } AimCam;
/// What a camera may be, as the agent says it.
typedef struct { MaybeF turn, tilt, lens; } AimHint;
/// A place of the body, in metres, and where the agent saw it, in shares of the picture's height. `holds`: how much it says of the camera,
/// 0 to 1: a hand is somewhere else in another pose.
typedef struct { const char *name; V3 at; float seen[2], holds; } AimPin;
LIST(AimPin, AimPins);
/// The model made light: few triangles, for hundreds of silhouettes. `loose`: of the arms, which a reference seldom holds as the model does.
typedef struct { V3 mid; float reach; V3s at; Tris tris; Flags loose; } AimShape;
/// `s`: the body as it stands.
AimShape aim_shape(Mem *m, const BodyOf *b, const Mesh *s);
/// The camera, for a picture of this shape (wide over high).
Eye aim_eye(const AimCam *a, const AimShape *s, float wide);
float aim_lens(const AimCam *a, const AimShape *s, float wide);     // millimetres on a 36 mm picture
float aim_wrap(float d);                                         // an angle from -180 to 180
/// `meets`: the best, shared over all, 0 to 1; `inner`: how well what is inside fits; `other`, if there `is` one: the next that is another
/// camera, and how much worse it is.
typedef struct { AimCam aim; float meets, inner; bool is; AimCam other; float worse; } Aimed;
/// `px`: the reference in the size `cut` was made at; `before`: a camera found earlier, which is stayed with when nothing is much better,
/// so that two looks can be compared; or NULL.
Aimed aim_find(Mem *m, const BodyOf *b, const Mesh *s, const AimShape *shape, const CutOf *cut, const Rgbas *px, const AimPins *pins, AimHint hint, const AimCam *before, unsigned threads);
/// The first look alone, for who looks closer in a way of their own (c/photo): cameras of up to 14 directions, the best first; `c`: how badly each fits.
typedef struct { float c; AimCam a; } AimFound;
LIST(AimFound, AimFounds);
AimFounds aim_ways(Mem *m, const AimShape *shape, const CutOf *cut, const AimPins *pins, AimHint hint, unsigned threads);
/// How alike the insides are from a camera: light and colour as laid out over both, 0 to 1.
/// A reference small, for `aim_inner`: made once for as many cameras as are tried.
typedef struct { size_t size[2]; Flags on; V3s lab; } AimPlate;
AimPlate aim_plate(Mem *m, const CutOf *cut, const Rgbas *px, unsigned threads);
float aim_inner(const BodyOf *b, const Mesh *s, const AimShape *shape, const AimCam *a, const AimPlate *p, unsigned threads);
