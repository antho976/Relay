// What a figure's clothes were given for their deepest poses, as bytes: for a draft, which is not mended anew (made.c). kept.c has the walk.
#pragma once
#include "dress/mend.h"

/// `laid`: of which sparser versions (src/rig/mend.rs `laid`), all noughts for none.
typedef struct { Mended is; uint8_t laid[32]; } FigMended;
void fig_mended_keep(Mem *m, Bytes *to, const FigMended *d);
/// The same again, in `m`, for a figure of so many points. False: it is none.
bool fig_mended_kept(Mem *m, const uint8_t *p, size_t n, size_t points, FigMended *out);
