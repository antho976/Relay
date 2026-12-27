// The shape of a boat's hull and what is laid on it: planks, ribs, rails. Its bow looks to -y, its left is +x. The C of
// src/vehicle/hull.rs. `t` runs from its bow (0) to its stern (1), `v` round it from its keel (0) to its rail (1).
#pragma once
#include "vehicle/shell.h"

typedef struct {
    D2s half, keel, rail, vee;   // by `t`: half its breadth at the rail, how high its keel and its rail are, how much of a V it is there
    D2s bow, stern;              // by height: where its bow and its stern are
    double full, lean;           // 2 a round belly, more for a squarer one; how much it leans in above
} Hull;

double hull_through(D2s k, double t);             // a smooth line through places (at, how much), that never goes past what they say
D3 hull_at(const Hull *k, double t, double v);
D3 hull_out(const Hull *k, double t, double v);
D3 hull_off(const Hull *k, double t, double v, double o);
D2 hull_seen(const Hull *k, double y, double z);     // where along and round it a place of its side is
double hull_reach(const Hull *k, double y, double z);   // how far out its side is there
/// A plank from edge to edge (by `t`), its inner face `i` and its outer face `o` off the hull at (lower, upper) edge. `inner`: none
/// is NULL.
void hull_plank(const Hull *k, Shell *outer, Shell *inner, Along low, Along high, D2 t, size_t n, D2 i, D2 o, double cut);
void hull_rib(const Hull *k, Shell *s, double t, D2 v, size_t n, double w, double h, double off);   // inside it, `w` wide and `h` deep
Edgeds hull_line(Mem *mem, const Hull *k, double v, D2 t, size_t n, double off);   // along it at a height round it
/// An outline (across, out) along a line whose way out is known at each of its points.
void hull_ribbon(Shell *s, Edgeds l, D2s o, bool round);
void hull_coil(Shell *s, D3 at, double r, double wire, size_t turns, double seed);   // a rope laid in rings on something flat
