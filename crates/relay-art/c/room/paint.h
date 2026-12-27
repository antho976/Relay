// What furniture is painted with: each stuff in each style, with the wear its years gave it. The C of src/world/room/paint.rs and carpet.rs.
#pragma once
#include "recipe/recipe.h"

/// What a recipe says of a piece's looks. c/call's `CallLooks` has the same in the same order.
typedef struct {
    Text style;
    RD3Opt color, cloth, glow;              // of its wood (or its paint, its shell), its cloth, and of what glows
    double age;
    uint32_t seed;
    D2 half;                                // a rug's or a mattress's half size, for what is drawn on it
    Text kind;
} RoomLooks;
/// Stuffs light goes through or comes from: not painted. False: it is none of them.
bool room_stuff(Mem *m, Text name, const RoomLooks *l, RStuff *out);
/// The coats of a stuff, put after those in `out`; false for what is not painted.
bool room_coats(Mem *m, Text name, const RoomLooks *l, RLayers *out);
/// How light lies on a painted stuff, beyond its colour. False: like any paint.
bool room_sheen(Text name, RStuff *out);
