// Vehicles whole (docs/ART.md, "Vehicles"): bodywork, wheels, cabins, hulls and sails, each moving part on a bone of its own that
// stands where it turns, with paint for them in three states and clips of what they do. The C of src/vehicle.
//
// What a recipe says of one is RVehicleSpec and RVehiclePiece of recipe/recipe.h; its kind is one of `vehicle_kinds` by then. Names of
// others are for what calls this to look up: `vehicle_kind`.
//
// Handed in: `Fewer`, which thins a mesh (solid_fewer of c/solid with no error allowed); `VehicleMats`, the ready materials
// (src/tex/mats.rs) and the numbers of fine tiles (src/tex/grain.rs, `number`).
// The Rust keeps the last three vehicles it made, as each part of a figure asks for all of it; here whoever wants several parts
// makes the craft once and keeps it.
#pragma once
#include "mesh/mesh.h"
#include "recipe/recipe.h"

typedef struct { const char *name, *other[3]; } VehicleKind;               // other names it goes by; NULL after the last
const VehicleKind *vehicle_kinds(size_t *n);
/// The name it goes by here for one of its names; NULL when there is no such vehicle.
const char *vehicle_kind(Text name);
/// About how many triangles it gets when nothing is said: as many as a game's budget for one thing seen close allows.
uint32_t vehicle_usual(Text kind);

/// One as it is put together (craft.h).
typedef struct Craft Craft;
typedef struct { const char *name, *parent; D3 at, about; } VehicleBone;   // `about`: what it turns about, as the model lies
/// Something for a game to hold on to: a seat, a hand, a lamp, a pipe's mouth. `rot` degrees about x, y, z.
typedef struct { const char *name, *bone; D3 at, rot; } VehiclePoint;
LIST(VehicleBone, VehicleBones);
LIST(VehiclePoint, VehiclePoints);

/// As it is drawn, whole. `coarse`: 1 as it is meant, 2 with points twice as far apart. What it does not know is a car.
Craft *vehicle_drawn(Mem *mem, Text kind, double coarse);
/// For a number of triangles, wrecked or not.
Craft *vehicle_built(Mem *mem, const RVehicleSpec *s);
VehicleBones vehicle_bones(const Craft *b);
VehiclePoints vehicle_points(const Craft *b);
/// One of its parts, all that is of one stuff on one bone: how many triangles it has before any are thinned (a part of none is
/// left out), what its stuff is called in that state, whether that has a grain.
typedef struct { const char *bone, *mat; size_t tris; bool grain; } VehiclePart;
size_t vehicle_parts(const Craft *b);
VehiclePart vehicle_part(const Craft *b, size_t part, Text kind, RVehicleState state);

/// A mesh with about so many triangles; false when it cannot be done.
typedef bool (*Fewer)(void *of, Mem *mem, const Mesh *m, size_t tris, Mesh *out);
/// The mesh of one part; what is wrong in words, NULL when nothing is.
const char *vehicle_mesh(Mem *mem, const Craft *b, size_t part, Fewer fewer, void *of, Mesh *out);

/// What it does by itself: its ready clips.
RClipRecipes vehicle_clips(Mem *mem, const Craft *b, Text kind, RSpan span);

/// What a ready material is told; what is not here is as it is by itself (`Look::default`).
typedef struct { const char *kind; RD3Opt color; double wear, dirt, age; RRealOpt rough, rust; double scale; uint32_t seed; } VehicleLook;
typedef struct {
    void *of;
    /// The coats of a ready material by its name; none when there is no such.
    RLayers (*made)(void *of, Mem *mem, const char *name, const VehicleLook *look);
    /// The number of a fine tile by its name, 0 for "none", -1 for none such.
    int (*grain)(const char *name);
} VehicleMats;
/// All its painted stuffs, as `a.texture(...)` says them.
RTexture vehicle_texture(Mem *mem, const Craft *b, const RVehicleSpec *s, RSpan span, const VehicleMats *mats);
/// What a picture cannot say of them, a clear coat, glass, light, added for those of `mats` that `all` has nothing of.
void vehicle_stuffs(Mem *mem, RTexts mats, RStuffs *all, RSpan span);
/// What `art_spec("vehicles")` says.
extern const char *const vehicle_told;
/// The piece of a vehicle that a shape is, however it was moved or worked on since; NULL for none.
const RVehiclePiece *vehicle_of(const RShape *s);
/// Gives every asset and figure of a recipe that holds a vehicle, and was told no other look, its own; `all`: its materials.
void vehicle_settle(Mem *mem, RRecipe *r, RStuffs *all, const VehicleMats *mats);
