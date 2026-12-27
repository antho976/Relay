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
D3 table_usual(Text what, Text kind, Text style);
void table_table(Shop *s, const RRoomPiece *p);
void table_drawer(Shop *s, Text name, const char *mat, D2 x, D2 z, double y, double deep, Text how);
void table_pull(Shop *s, Text how, double x, double y, double z, double w);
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
D3 small_usual(Text kind);
void small_pot(Shop *s, const char *mat, D3 p, D2s out, double wall, size_t seg);
void small_loaf(Shop *s, D3 p, double a, double r, double yaw);
void small_dress(Shop *s, Text style, size_t k, double w, double z);
void small_things(Shop *s, const RRoomPiece *p);
// ---- light.c
D3 light_usual(Text kind, Text style);
void light_candle(Shop *s, double x, double y, double z, double r, double h);
void light_lamp(Shop *s, const RRoomPiece *p);
// ---- cook.c
RTexts cook_usual_run(Mem *m, Text style);
D3 cook_size(RTexts units, Text style);
void cook_kitchen(Shop *s, const RRoomPiece *p);
void cook_pot(Shop *s, double x, double y, double z);
// ---- shell.c
const char *shell_usual(Text what, Text style);
D3 shell_hole(Text of);
void shell_wall(Shop *s, const RRoomPiece *p);
void shell_floor(Shop *s, const RRoomPiece *p);
void shell_ceiling(Shop *s, const RRoomPiece *p);
void shell_door(Shop *s, const RRoomPiece *p);
void shell_window(Shop *s, const RRoomPiece *p);
void shell_corner(Shop *s, const RRoomPiece *p);
