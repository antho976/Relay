// src/tex/tone.rs in C: the colour paint has at a few places of a surface, told without painting it. What a coat is (Coat, the Rust's Layer;
// Paint, Mat of src/tex/mod.rs) is written here, the lowest that wants it, and how much of it is where (src/tex/paint.rs).
#pragma once
#include "tex/field.h"

/// A colour in linear light; along the colours, evenly spread, as the field goes from 0 to 1; or a real one, scanned, which
/// the part that has the scans tells.
typedef enum { PAINT_NONE, PAINT_ONE, PAINT_RAMP, PAINT_SCAN } PaintIs;
typedef struct { PaintIs is; D3 one; Field field; D3s colours; const void *scan; } Paint;
/// One coat: what it says nothing of (NULL, PAINT_NONE) stays as it was under it.
typedef struct {
    Paint color, glow;
    const Field *rough, *metal, *height, *mask, *alpha, *lean;     // `lean`: three, or none
    double level, fill, wet;       // `wet`: how much of what it lies on comes up into it, mixed as pigments are
    bool multiply;
    uint8_t grain;                 // which fine tile is its last millimetre, 0 for one said to have none, and how many times its true size;
                                   // a size of 0: it says nothing of it, and what lies under it stays
    double grain_scale;
    const char *like;
    const Field *clear;            // how much of its glass is glass there; NULL: it says nothing of it
} Coat;
LIST(Coat, Coats);

/// The colours of a scan at each place of a batch; false when there is no such scan.
typedef struct { void *of; bool (*color)(void *of, const void *scan, Batch *b, const Scene *s, V3s out); } Scans;

/// How much of a coat there is at each place, 0 to 1; false where it is nowhere to be seen.
bool coat_cover(const Coat *l, Batch *b, const Scene *s, Floats out);
/// `over` laid on `under`, so much of it, and so wet that they mix.
V3 coat_wet(V3 under, V3 over, float mask, float wet);
/// A paint's colour at each place.
void coat_colour(const Paint *p, Batch *b, const Scene *s, const Scans *scans, V3s out);
/// Why a coat cannot be worked out for these places, or NULL (`field_wrong`).
const char *coat_wrong(const Coat *l, const Batch *b, const Scene *s);

/// A material's colour, linear, at each place whose surface faces so (`n` as long as `p`). `part`: the part of the model they
/// are on; `frames`: how each of its parts lies. NULL, or why it cannot be told.
const char *tone_at(Coats mat, Frames frames, const Above *above, const Scans *scans, uint32_t part, V3s p, V3s n, unsigned threads, V3s out);
