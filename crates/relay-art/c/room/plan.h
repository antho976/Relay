// Whole rooms: a tavern, a bedroom, a dungeon cell, a laboratory and an office. The C of src/world/room/plan.rs.
#pragma once
#include "room/paint.h"
#include "room/room.h"

/// One piece and all the places it stands at: x, y, z and its yaw; `size`: its pictures' side. c/call's `CallItem` has the same in the same order.
typedef struct { Text name; RRoomPiece piece; RoomLooks looks; RReal4s at; uint32_t size; } RoomItem;
LIST(RoomItem, RoomItems);
typedef struct { Text name, ask; } RoomAsk;                             // ask: JSON, as a recipe's render() is asked
LIST(RoomAsk, RoomAsks);
typedef struct { RoomItems items; RoomAsks renders; } RoomPlan;
/// `kind`: any other than the first four is an office. `size`: at least what is usual for it, and even.
void room_whole(Mem *m, Text kind, D2 size, uint64_t seed, RoomPlan *out);
D2 room_least(Text kind);
/// A piece as large, as full and as worn as one usually is, and how it looks when nothing is said.
RRoomPiece room_plain(const char *what, const char *kind, const char *style);
RoomLooks room_looks(const RRoomPiece *p);
