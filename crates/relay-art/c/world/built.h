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
D3 moved_by(const void *of, D3 p);
#define MOVED(x, y, z) MAP(moved_by, (Moved){.by = {{x, y, z}}})
