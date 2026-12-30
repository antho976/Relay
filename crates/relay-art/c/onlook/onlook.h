// `look`: a model's file as its maker has to see it, in one call, whoever made it: whole and close, lit and as clay, beside a piece of the photograph, from
// the same cameras as last time and beside how it was before; and in words only what is wrong, worst first, nothing where nothing is.
//
//   OnlookKept *k = onlook_kept(&own);                  // stays from call to call: the last files unpacked, so that the next look is there in a moment
//   Doc *answer = onlook_call(&m, k, &with, request);
//   onlook_let(k);                                      // what it holds goes; it may be asked again
//
// Places are said and told as all else here has them, Z up and the front to -Y: a .glb's (x, y, z) is (x, -z, y). What is wrong is found by c/eye, versions are kept by c/since, and what is
// not lit is drawn by c/sight: here is who asks them, and what is kept.
#pragma once
#include "file/json.h"
#include "render/shoot.h"
#include "stuff/doc.h"

typedef struct OnlookKept OnlookKept;
/// `shelf`: a GrainShelf, or NULL.
typedef struct { const char *root; void *shelf; unsigned threads; Stop stop; } OnlookWith;
OnlookKept *onlook_kept(Mem *m);
Doc *onlook_call(Mem *m, OnlookKept *k, const OnlookWith *with, const Json *req);
void onlook_let(OnlookKept *k);
