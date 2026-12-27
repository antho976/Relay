// Vehicles whole (docs/ART.md, "Vehicles"): bodywork, wheels, cabins, hulls and sails, each moving part on a bone of its own that
// stands where it turns, in three states: clean, dirty, wrecked. The C of src/vehicle.
//
// Handed in: `Fewer`, which thins a mesh (c/solid: solid_fewer with no error allowed). The Rust keeps the last three vehicles it
// made, as each part of a figure asks for all of it; here whoever wants several parts makes the rig once and keeps it.
#pragma once
#include "vehicle/rig.h"

typedef enum { STATE_CLEAN, STATE_DIRTY, STATE_WRECKED } State;
typedef struct { const char *kind; bool wrecked; uint64_t seed; uint32_t tris; } VehicleSpec;

/// The name it goes by here for one of its names; NULL when there is no such vehicle.
const char *vehicle_kind(const char *name);
/// About how many triangles it gets when nothing is said: as many as a game's budget for one thing seen close allows.
uint32_t vehicle_usual(const char *kind);
/// As it is drawn, whole. `coarse`: 1 as it is meant, 2 with points twice as far apart. What it does not know is a car.
Rig vehicle_drawn(Mem *mem, const char *kind, double coarse);
/// For a number of triangles, wrecked or not.
Rig vehicle_built(Mem *mem, const VehicleSpec *s);

/// A mesh with about so many triangles; false when it cannot be done.
typedef bool (*Fewer)(void *of, Mem *mem, const Mesh *m, size_t tris, Mesh *out);
/// The mesh of one part; what is wrong in words, NULL when nothing is.
const char *vehicle_mesh(Mem *mem, const Rig *b, size_t part, Fewer fewer, void *of, Mesh *out);

// ---- wreck.c
void wreck_of(Rig *b, const char *kind, uint64_t seed);
typedef struct { D3 at; double far; } Fire;
typedef struct { const Fire *p; size_t n; } Fires;
Fires wreck_burnt(const char *kind);          // where fire was, for the paint
