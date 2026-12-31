// Long hair by the locks a maker drew: each line is the middle of one lock, from its root on, and the hairs that fill it are made here, and the strips a
// game without hairs shows, from the same locks. Where a lock goes is the maker's; what is done here is what is tedious by hand: thousands of hairs that
// fall together into smaller locks and those into fine ends, wave together, lie on the skin and never in it, and some that go their own way.
#pragma once
#include "groom/abc.h"
#include "groom/own.h"
#include "mesh/mesh.h"

/// strands: hairs in all, 0 for as many as cover it; tris: triangles of the strips; vary: how much lighter one hair is than the next; hairs: whether they
/// are wanted. The numbers of each lock are those of GroomOwn: `lock` how wide it is, `wide` a hair of it, root, tip, clump, curl, wave, fly, under, density.
typedef struct { size_t strands, tris; uint32_t seed; float vary; bool hairs; unsigned threads; } GroomLocksWith;
/// hairs: metres, Z up, their colours linear. The strips: uv and n by corner; pictures `side` high and wide, color 4 a pixel, the others 3 (orm: light from
/// round about, roughness, metal). many: hairs in all, also where they are not wanted; bare: the share of locks that got no strip.
typedef struct {
    size_t many, side; float bare, wide;
    GroomBunch hairs;
    V3s at, n; V2s uv; Tris tris;
    Flags color, normal, orm;
} GroomLocked;
void groom_locks(Mem *m, const GroomOwn *o, const Mesh *skin, const GroomLocksWith *with, GroomLocked *out);
