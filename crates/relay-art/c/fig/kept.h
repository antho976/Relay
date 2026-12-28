// A whole figure on the shelf, for the next time this program starts: the Rust keeps its body, its clips, what swings and what was mended each by
// itself (src/engine.rs, `keep_if`); here all of it is one thing, under a key of all it is made from (make/figure.c).
#pragma once
#include "fig/ask.h"

/// All of a figure that was made, as bytes. False: it is none that can be kept, or larger than what is.
bool fig_keep(Mem *m, Bytes *to, const FigAll *a, const FigNotes *unmade);
/// The same again, all of it in `m`, but for its key. False: they are no figure.
bool fig_kept(Mem *m, const uint8_t *p, size_t n, FigAll *out, FigNotes *unmade);
/// A body before it has clips and paint (`fig_body`), with what swings on it.
bool fig_body_keep(Mem *m, Bytes *to, const struct Figure *f);
bool fig_body_kept(Mem *m, const uint8_t *p, size_t n, struct Figure *out);
bool fig_body_kept_all(const struct Figure *was, const struct Figure *is);
/// Whether nothing of one is missing in the other: for the test, which a part that is neither written nor read would get past otherwise.
bool fig_kept_all(const FigAll *was, const FigAll *is);
