// Several .glb files as the one the window draws: `Shown::whole` of src/show.rs.
#pragma once
#include "tree/tree.h"
#include "file/bytes.h"

/// Where one stands beside others, Z up; or, `placed`, where a recipe puts it, and then all of it is part `part`.
typedef struct { V3 put; bool placed; Xf by; uint32_t part; } PackedStand;
LIST(PackedStand, PackedStands);
/// What its triangles are of: nothing said; all of one part; or, surface by surface, rows of [part, how many].
typedef enum { PACKED_NONE, PACKED_ALL, PACKED_EACH } PackedRuns;
typedef struct { const char *name; bool many; Bytes glb; PackedRuns runs; uint32_t all; Tree *each; PackedStands stands; } PackedPiece;
typedef struct Packed Packed;
Packed *packed_open(Mem *m);
/// Why it cannot be, or NULL.
const char *packed_add(Packed *to, const PackedPiece *p);
Bytes packed_done(Packed *p, Tree *parts);
/// Its three steps by themselves, for another who puts files together (onefile.c): one opened, a material that says only its name dressed by it, all of it bound.
const char *packed_opened(Mem *m, const Bytes *b, Tree **doc, const uint8_t **bin, size_t *n);
void packed_dressed(Mem *m, Tree *mat);
Bytes packed_bound(Mem *m, Tree *doc, Bytes *bin, Tree *numbers, Tree *views);
/// A file with the pictures that lie beside it put inside.
const char *packed_gathered(Mem *m, const char *root, const Bytes *glb, const char *path, Bytes *out);

// ---- what it asks of the rest, whose headers have names that c/rig has too
void service_guess(Text name, float color[3], float *metal, float *rough, float *glass);    // what a material's name alone says of it
const char *service_inside(Mem *m, const char *root, Text rel, Tree **wrong);
const char *service_read(Mem *m, const char *path, bool text, Bytes *out);
