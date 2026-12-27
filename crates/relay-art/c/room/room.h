// Furniture and rooms: what one sits, lies, eats and works on, what things are kept in, lamps, rugs and kitchens in four styles, and the walls,
// floors, doors and windows of whole rooms on a grid. The C of src/world/room.
//
// Each piece is joined as it would be, board by board; what opens is a part of its own with its origin on its hinge.
#pragma once
#include "world/world.h"

/// Something of it that opens, turns or comes out. `axis`: the way its hinge points, or the way it slides; `most`: degrees, or metres.
typedef struct { Text name; D3 at, axis; bool slides; double most; } RoomMover;
LIST(RoomMover, RoomMovers);
typedef struct { uint8_t part; const char *mat; int mover; D3 lo, hi; } RoomPart;        // mover -1: it stands still; where it lies
LIST(RoomPart, RoomParts);
/// All of a piece: each part's number, its stuff, what moves it and where that lies, and what moves.
typedef struct { RoomParts parts; RoomMovers movers; } RoomWhole;

/// Where a piece shines from: watts, and whether as a flame.
typedef struct { D3 at; double watts; bool flame; } RoomLight;
LIST(RoomLight, RoomLights);

/// Whatever a recipe can grow, pieces of rooms among it: `world_grow` for all the others. One that is asked for part by part is made once, when
/// `needs->kept` is there.
Why room_grow(Mem *m, const RGrown *g, const WorldNeeds *needs, Mesh *out);
Why room_split(Mem *m, const RRoomPiece *p, RoomWhole *out);                   // `room::split`: all of it, whatever `only` says
Why room_lights(Mem *m, const RRoomPiece *p, RoomLights *out);
Why room_mats(Mem *m, const RRoomPiece *p, RoomParts *out);                    // `room::mats`: the parts of what `only` says
