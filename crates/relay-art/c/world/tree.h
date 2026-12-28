// Leaves, blades and fronds as they are laid: what tree.c, leaf.c, plant.c, meadow.c and bed.c share.
#pragma once
#include "stuff/leafage.h"
#include "world/in.h"

/// With the way each is lit as a part of the whole crown.
typedef struct { Skin k; V3s ways; Floats own; } Leaves;
/// Where leaves are: from `at` along `dir`, the face `up`, lit as `lit`, moved by `wind` at the foot and at the end.
typedef struct { D3 at, dir, up, lit; V2 wind; float own; } Laid;
void grove_leaf(Mem *m, Leaves *l, const Laid *on, D2 size, double bend, bool lobes, bool plain);
void grove_spray(Mem *m, Leaves *l, const Laid *on, D2 size, double droop, double fold, size_t segs, LeafTile tile, bool flip);
double grove_out(double roll, bool spread);
double grove_ribs(double x, double y, double along, double r, uint32_t seed);
void grove_tri(Mem *m, Leaves *l, const uint32_t v[3], const V2 uv[3], float own);
Mesh grove_leaves_mesh(Mem *m, Leaves *l);
void grove_frond(Mem *m, Leaves *l, D3 from, double a, double rise, double long_, double falls, size_t n, double reach, double phase, size_t lace);
Mesh grove_mesh(Mem *m, const RTree *s, uint8_t part, uint8_t level, Why *why);
// ---- leaf.c
void foliage_ivy(Mem *m, Leaves *l, const Laid *on, D2 size, const double curl[3]);
void foliage_broad(Mem *m, Leaves *l, const Laid *on, D2 size, const double curl[3], const D2 *line, size_t n);
extern const D2 foliage_heart[7];
void foliage_pinna(Mem *m, Leaves *l, const Laid *on, D2 size, size_t n, double luck);
// ---- plant.c, meadow.c
void plant_blade(Mem *m, Leaves *l, D3 foot, double a, double lean, double high, double wide_, double bow, size_t steps, float own);
Mesh plant_mesh(Mem *m, const RPlant *s, uint8_t part, uint8_t level, const WorldNeeds *needs, Why *why);
Leaves meadow_leaves(Mem *m, const RPlant *s, uint8_t part, uint8_t level);
bool bed_is(Text kind);
Mesh bed_mesh(Mem *m, const RPlant *s, uint8_t part, uint8_t level);
