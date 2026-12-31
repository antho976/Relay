// A figure's hair by the strand, as the file a game engine takes strands from (Alembic, in the form its library calls Ogawa), and the guides of
// what swings as a mesh for it. The C of src/groom/abc.rs, to the last byte.
//
//   Bytes file; Json said;
//   if (groom_written(m, f, threads, &file, &said)) ..            // said: what is in it, a line for each of its groups in their order
#pragma once
#include "file/json.h"
#include "groom/groom.h"

/// The strands of a figure's hair at rest. false: it has none.
bool groom_written(Mem *m, const Figure *f, unsigned threads, Bytes *file, Json *said);
/// The materials of the strips that stand for those hairs in its mesh, each once.
Words groom_instead(Mem *m, const Figure *f);
/// The guides of what swings as slips of a mesh as narrow as a hair, on the bones they swing by, to be written as a .glb. An engine whose groom takes
/// the weights of its guides from the nearest place of a mesh has them exact by this one. false: none swings.
bool groom_guides(Mem *m, const Figure *f, Figure *out);
/// One groom's strands as a game has them, in its centimetres and axes: how many points each has, those, how wide and of what colour each is. `guides`: so many
/// of the first are lines that are not drawn; the engine moves those.
typedef struct { Ids counts; V3s at, color; Floats wide; size_t guides; } GroomBunch;
GroomBunch groom_bunch(Mem *m, const Groom *g, unsigned threads);
/// What the engine is told of it, an entry of the list `groups`.
void groom_bunch_said(JsonOut *o, const Groom *g, const GroomBunch *b);
/// Bunches of straight lines through points, each as wide at each point, in the colour it has there, and of a group.
Bytes groom_curves(Mem *m, Ids counts, V3s at, Floats wide, V3s color, Ids group, Ids guide);
/// Whether any of it hangs free enough to swing.
bool groom_swings(const Groom *g);
