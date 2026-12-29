// What the files of c/room give each other: every kind of furniture and of a room's own pieces, put on a workbench.
#pragma once
#include "room/shop.h"

// ---- seat.c
D3 seat_usual(Text kind, Text style);
void seat_turned_leg(Shop *s, const char *mat, D2 p, double z0, double z1, double w);
void seat_shaped(Shop *s, const char *mat, double x0, double x1, double y, double t, Curve low, Curve high);
void seat_seat(Shop *s, const RRoomPiece *p);
void seat_fielded(Shop *s, const char *mat, D2 lo, D2 hi, double y, double t);
// ---- table.c
D3 desk_usual(Text what, Text kind, Text style);
void desk_table(Shop *s, const RRoomPiece *p);
void desk_runners(Shop *s, D2 x, D2 z, double y, double deep, Text how);
void desk_loose_drawer(Shop *s, Text name, const char *mat, D2 x, D2 z, double y, double deep, Text how);       // it alone, without what it runs on
void desk_drawer(Shop *s, Text name, const char *mat, D2 x, D2 z, double y, double deep, Text how);
void desk_pull(Shop *s, Text how, double x, double y, double z, double w);
// ---- store.c
D3 store_usual(Text what, Text kind, Text style);
void store_store(Shop *s, const RRoomPiece *p);
void store_door(Shop *s, Text name, const char *mat, D2 x, D2 z, double y, double side, Text how);
// ---- soft.c
D3 soft_usual(Text what, Text kind, Text style);
void soft_mattress(const RRoomPiece *p, D3 o[2]);
bool soft_covers(Mem *m, const RRoomPiece *p, RShape *out);
void soft_bed(Shop *s, const RRoomPiece *p);
void soft_rug(Shop *s, const RRoomPiece *p);
// ---- small.c
D3 trinket_usual(Text kind);
void trinket_pot(Shop *s, const char *mat, D3 p, D2s out, double wall, size_t seg);
void trinket_loaf(Shop *s, D3 p, double a, double r, double yaw);
void trinket_dress(Shop *s, Text style, size_t k, double w, double z);
void web_hang(Shop *s, const RRoomPiece *p);
void trinket_things(Shop *s, const RRoomPiece *p);
// ---- light.c
D3 lit_usual(Text kind, Text style);
void lit_candle(Shop *s, double x, double y, double z, double r, double h);
void lit_lamp(Shop *s, const RRoomPiece *p);
// ---- cook.c
RTexts cook_usual_run(Mem *m, Text style);
D3 cook_size(RTexts units, Text style);
void cook_kitchen(Shop *s, const RRoomPiece *p);
void cook_pot(Shop *s, double x, double y, double z);
// ---- shell.c
const char *bare_usual(Text what, Text style);
D3 bare_hole(Text of);
void bare_wall(Shop *s, const RRoomPiece *p);
void bare_floor(Shop *s, const RRoomPiece *p);
void bare_ceiling(Shop *s, const RRoomPiece *p);
void bare_door(Shop *s, const RRoomPiece *p);
void bare_window(Shop *s, const RRoomPiece *p);
void bare_corner(Shop *s, const RRoomPiece *p);
