// A .gltf and what lies beside it, its numbers and its pictures, as the one .glb that all else here reads. It leans on JSON alone (c/tree), so that whoever
// reads files may ask it.
#pragma once
#include "file/bytes.h"
#include "tree/tree.h"

/// `read`: a file beside it by its name; NULL or why not.
typedef struct { void *of; const char *(*read)(void *of, Mem *m, const char *name, Bytes *out); } GaugeFrom;
const char *gauge_pack(Mem *m, const uint8_t *gltf, size_t n, GaugeFrom from, Bytes *out);
/// What was read of `path`, made one file where that is a .gltf, and left as it is where not. NULL or why not.
const char *gauge_whole(Mem *m, const char *path, Bytes *b);
bool gauge_gltf(const char *path);               // a name that ends so
