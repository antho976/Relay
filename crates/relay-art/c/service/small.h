// Small files for phones and the web, for the calls that write them (small.c).
#pragma once
#include "small/small.h"
#include "tree/tree.h"

/// `together`: all of it as one file of that name, which shares its sheets; NULL: a file each.
typedef struct { bool is; SlimWant want; const char *together; } ServiceSmall;
/// small=, kb=, tris=, side= and together= of a call. NULL or what is wrong with them.
const char *service_small_ask(Mem *m, const Tree *req, bool web, unsigned threads, ServiceSmall *out);
Tree *service_small_said(Mem *m, const SlimReport *r);
/// `far`: its sparser versions, of a plain file alone; `tris`: of it and of them.
typedef struct { Bytes glb, far[2]; size_t tris[3]; Tree *said; } ServiceMade;
/// Several .glb files by their names as one small one.
const char *service_small_of(Mem *m, const ServiceSmall *how, const char *const *names, const Bytes *files, size_t n, ServiceMade *out);
/// A picture as a .ktx2. `how`: NULL for what its name says it wants. NULL or why not.
const char *service_ktx(Mem *m, const uint8_t *file, size_t n, const char *how, const char *name, double fine, unsigned threads, Bytes *out, Tree **said);
