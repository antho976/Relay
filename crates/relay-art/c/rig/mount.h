// What is mounted on a body, src/rig/mount.rs in C: a medallion on a breastplate, a gem on a hood, a buckle. Its place is a bone, how far along
// it and how many degrees round it (`spine_04:.5@0`); it goes on the outermost of what is worn there, flat on it or bent to it.
#pragma once
#include "rig/rig.h"

/// Reads a place such as `spine_04:.5@20` off the bones: from where to look, and which way (star_lines::look, with its bones in `of`).
/// False: `why` is what it says is wrong.
typedef struct { void *of; bool (*look)(void *of, Mem *m, const char *place, D3 *from, D3 *way, const char **why); } PlaceAsk;
/// Whether a face, met at a place, is of what is worn there however far off the body it stands: a skirt. NULL or no `is`: none.
typedef struct { const void *of; bool (*is)(const void *of, size_t face, V3 at); } FarAsk;
typedef struct { V3 at, out; } OnSkin;
/// Where the surface is at a place, and the way out of it.
bool mount_point(Mem *m, const PlaceAsk *bones, const Bvh *on, const char *place, const FarAsk *far, OnSkin *out, const char **why);

/// The ground under a thing laid on a surface: its frame (right, up and out), and how far it rises over that.
typedef struct { V3 ways[3], at; float half[2]; Floats high; float lift; } Ground;
Ground mount_ground(Mem *m, const Bvh *on, OnSkin at, const float half[2], bool bend, float sink);
Ground mount_plumb(OnSkin at, float sink);                              // where something hangs down from a place
void mount_at_belt(Mem *m, Ground *g, Tri3s belt, float sink);          // up or down to the middle of the belt worn there
/// Swung out about the line it hangs from until all of `kit` is clear of what is worn below. False: the triangle it is not clear of, and how
/// far it would have to stand off there.
bool mount_clear(Mem *m, Ground *g, const Bvh *on, V3s kit, Tri3s belt, size_t *tri, float *deep);
Xf mount_xf(const Ground *g);
V3 mount_seat(const Ground *g);
void mount_lay(Mem *m, const Ground *g, Mesh *mesh);                    // moves its points in place
void mount_half(const Mesh *mesh, bool bend, float out[2]);
