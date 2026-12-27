// What is built of the masons' pieces (`Works`): houses, paving, gothic stonework, towers and castles.
#pragma once
#include "world/in.h"

// ---- house.c
Mesh house_mesh(Mem *m, const RHouse *h, uint8_t part, uint8_t level);
typedef struct { D3 lo, hi; } HouseRoom;
LIST(HouseRoom, HouseRooms);
HouseRooms house_rooms(Mem *m, const RHouse *h);                 // the lit ones, each from its lowest corner to its highest: nothing of the house's walls belongs in one

/// Moved by so much; -0 of a place that is not moved is kept by none of these.
typedef struct { D3 by; Map then; } Moved;
D3 carted_by(const void *of, D3 p);
#define MOVED(x, y, z) MAP(carted_by, (Moved){.by = {{x, y, z}}})

// ---- gothic.c
/// An arch struck from two middles at the height of its feet.
typedef struct { double half, foot, spring, r, x; } Arch;
Arch gothic_arch(double half, double foot, double spring, double point);
double gothic_top(const Arch *a, double out);
/// The line `out` metres round it, from its left foot over its top to its right one: `seg` bits a side, and the heights a jamb has places at.
D2s gothic_line(Mem *m, const Arch *a, double out, size_t seg, const double *jamb, size_t jambs);
D2s gothic_plain(Mem *m, const Arch *a, double out, size_t seg);
void gothic_right(Skin *k, size_t from);                         // right side out, whichever way it was drawn
/// What is drawn on: a builder, its material, what the mouldings, shafts and leaves are of, and where the drawing lies.
typedef struct { Works *w; size_t part, carve; Map at; size_t fine; } Draw;
void gothic_led(const Draw *d, D2s line, bool closed, double y, D2s section, const double *scale);    // `scale` (NULL: 1): of each place on the line
void gothic_bar(const Draw *d, D2s line, bool closed, double y, double half, double deep);
void gothic_roll(const Draw *d, D2s line, bool closed, double y, double r, const double *scale);
void gothic_mould(const Draw *d, D2s line, bool closed, double y, double half, double out);
void gothic_crockets(const Draw *d, D2 a, D2 b, double y, double size, size_t n);
void gothic_block(const Draw *d, D3 lo, D3 hi);
void gothic_wedge(const Draw *d, double x0, double x1, D2s side);
void gothic_front(const Draw *d, D2 a, D2 b, D2 c, double y0, double y1, size_t part);
void gothic_finial(const Draw *d, double x, double y, double z, double h);
void gothic_pinnacle(const Draw *d, double x, double y, double z, double half, double h);
void gothic_rose(const Draw *d, D2 at, double r, uint32_t n, double y, double bar, double deep);
void gothic_pier(Works *w, size_t part, double half, double high, size_t fine, Map at);
Mesh gothic_mesh(Mem *m, const RGothic *g, uint8_t part, uint8_t level);
// ---- paving.c
Mesh paving_mesh(Mem *m, const RPaving *p, uint8_t part, uint8_t level);

// ---- last.c
LIST(Mesh, Meshes);
/// One part of what is made whole: made, or out of the ones made last. `name`: what it is, no two the same for what is not the same.
typedef Why (*Whole)(Mem *m, const void *of, uint8_t level, const WorldNeeds *needs, Meshes *out);
Why last_part(Mem *m, const WorldNeeds *needs, Text name, uint8_t part, uint8_t level, Whole make, const void *of, Mesh *out);
RShape last_coarser(Mem *m, const RShape *s, uint8_t by);        // the same made coarser by so many steps, where only its large shape counts
/// The same as it is `level` steps away; false: it is one that is made fine, or nothing that was grown.
bool last_at_level(Mem *m, const RShape *s, uint8_t level, RShape *out);
// ---- castle.c, ruin.c
Why castle_mesh(Mem *m, const RCastle *c, uint8_t part, uint8_t level, const WorldNeeds *needs, Mesh *out);
Why ruin_mesh(Mem *m, const RRuin *r, uint8_t part, uint8_t level, const WorldNeeds *needs, Mesh *out);
