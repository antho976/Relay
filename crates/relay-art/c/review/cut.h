// A reference picture, and the subject found in it. The C of src/review/cut.rs.
#pragma once
#include "ask/look.h"

/// A picture read, no larger than it has to be; `by`: how many of its pixels make one here.
typedef struct { size_t w, h; Rgbas px; float by; } PlateOf;
/// Averaged down, or as it is; never larger.
Rgbas plate_shrink(Mem *m, size_t w, size_t h, const Rgba *px, const size_t to[2], unsigned threads);
bool plate_read(Mem *m, const void *file, size_t n, size_t side, unsigned threads, PlateOf *out, const char **why);
