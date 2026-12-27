// A place written for an engine: what stands in it, its copies, its sky, sun, fog and mist, in Unreal's centimetres with Z up and Y the other
// way. The C of src/place/out.rs.
#pragma once
#include "place/lay.h"
#include "render/aloft.h"

/// How strongly one of a mesh's materials shines, and whether it is glass (gltf::glows).
typedef struct { V3 light; bool glass; } PlaceGlow;
LIST(PlaceGlow, PlaceGlows);
/// What an asset shines with, in its own metres: a flame or a bulb all round, a sign or a window from its face.
typedef struct {
    D3 at;
    bool faces;                             // whether it shines one way, and which; else all round
    D3 way;
    D2 size;                                // how wide and how high its face is; how far round a bulb
    D3 cd;                                  // how strongly it shines the way it looks: its brightness times its face
    double free;                            // what share of the ways out from it are open: little for one in a room
} PlaceLamp;
LIST(PlaceLamp, PlaceLamps);
/// What in a mesh shines, piece by piece.
PlaceLamps stead_lamps(Mem *m, const Mesh *of, const PlaceGlows *glows, unsigned threads);
typedef struct { Text asset; PlaceLamps lamps; } PlaceShine;
LIST(PlaceShine, PlaceShines);

/// Where a thing that is put stands, as Unreal has it: `{"location": .., "quat": ..}`.
void stead_there(JsonOut *to, D3 at, D3 rot);
/// Copies as ten floats each, the least byte first: where, the quaternion, how large, and how much lighter and warmer it is than the next.
Bytes stead_copies(Mem *m, const Twins *twins);
typedef struct { Text name; Bytes data; } PlaceFile;
LIST(PlaceFile, PlaceFiles);
/// What a place is, and its files. `sky`: the place's, read, or NULL; `grain`: may be NULL; `low`: its lowest ground; `had`: what was written of
/// it last time, for a sky that is the same.
void stead_written(Mem *m, Text name, const RPlace *p, const PlaceLaid *level, const SkyAsk *sky, const SkyGrain *grain, float low, const PlaceShines *shine, const Json *had, unsigned threads, PlaceFiles *files, JsonOut *said);
