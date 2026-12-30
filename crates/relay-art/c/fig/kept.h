// A whole figure on the shelf, for the next time this program starts: the Rust keeps its body, its clips, what swings and what was mended each by
// itself (src/engine.rs, `keep_if`); here all of it is one thing, under a key of all it is made from (make/figure.c).
#pragma once
#include "fig/ask.h"

/// All of a figure that was made, as bytes. False: it is none that can be kept, or larger than what is.
bool fig_keep(Mem *m, Bytes *to, const FigAll *a, const FigNotes *unmade);
/// The same again, all of it in `m`, but for its key. False: they are no figure.
bool fig_kept(Mem *m, const uint8_t *p, size_t n, FigAll *out, FigNotes *unmade);
/// Pictures by themselves, as those a crowd shares.
bool fig_maps_keep(Mem *m, Bytes *to, const FigMaps *of);
bool fig_maps_kept(Mem *m, const uint8_t *p, size_t n, FigMaps *out);
/// A body before it has clips and paint (`fig_body`), with what swings on it.
bool fig_body_keep(Mem *m, Bytes *to, const struct Figure *f);
bool fig_body_kept(Mem *m, const uint8_t *p, size_t n, struct Figure *out);
bool fig_body_kept_all(const struct Figure *was, const struct Figure *is);
struct Figure; struct Stage;
/// What names a body with all that is on it; false: it is none that can be kept.
bool fig_known(const struct Figure *f, uint8_t key[32]);
/// What names a clip of that body: what is asked of it, the things round it, and the clips there are before it (`done`: Clips of rig/rig.h).
bool fig_clip_known(const uint8_t body[32], const struct Figure *f, const RClipRecipe *r, const struct Stage *s, const void *done, uint8_t key[32]);
/// A clip of a body (`of`: FigClipOf, `clip`: a Clip), and again for the same body.
typedef struct { const struct Figure *on; const void *clip; } FigClipOf;
bool fig_clip_keep(Mem *m, Bytes *to, const void *of);
bool fig_clip_kept(Mem *m, const Bytes *b, const struct Figure *on, void *clip);
/// What `fig_fewer` made of a figure: its skin, what that hangs on and its shapes (`of`: a Figure); again for one that is as `on` in all else; and what
/// names it: `poses`: where its points are at each of `many` moments, `size`: dress_size of it.
bool fig_thin_keep(Mem *m, Bytes *to, const void *of);
bool fig_thin_kept(Mem *m, const Bytes *b, const struct Figure *on, struct Figure *out);
bool fig_thin_known(const struct Figure *f, const V3s *poses, size_t many, size_t tris, float size, uint8_t key[32]);
/// Whether nothing of one is missing in the other: for the test, which a part that is neither written nor read would get past otherwise.
bool fig_kept_all(const FigAll *was, const FigAll *is);
