// A .glb open for `fine`: its JSON, that can be changed, its numbers, and each surface as it stands in the world. See fine.h.
#pragma once
#include "fine/fine.h"

/// A surface of a mesh, where its first node puts it: `at` in the world, `uv` as the file has it (v down).
typedef struct { size_t mesh, prim; uint32_t mat; const char *node, *mesh_name; Tree *is; V3s at; V2s uv; Tris tris; } FinePart;
LIST(FinePart, FineParts);
typedef struct { Mem *m; Tree *doc; Bytes bin; FineParts parts; size_t read; const char *why; } FineFile;       // read: numbers of its surfaces, in all
bool weft_open(Mem *m, const uint8_t *glb, size_t n, FineFile *out);
bool weft_no(FineFile *f, const char *how, ...) __attribute__((format(printf, 2, 3)));
size_t weft_many(const Tree *t);
Tree *weft_list(FineFile *f, const char *key);         // one that is made where there is none
Tree *weft_in(FineFile *f, Tree *of, const char *key); // the same of an object in another
const char *weft_called(FineFile *f, const Tree *t, const char *other);
/// New numbers at the end of the file, and which accessor they are.
size_t weft_floats(FineFile *f, const float *p, size_t count, int each, bool box);
size_t weft_whole(FineFile *f, const uint32_t *p, size_t count);
size_t weft_picture(FineFile *f, const Bytes *png, const char *name, bool near);        // which texture it is
