// OpenEXR pictures, for skies: one part, in lines or tiles, of half, float or whole numbers, packed not at all or by RLE, ZIP, PIZ or
// PXR24. The kinds that throw detail away (B44, DWA) are refused by name. The C of src/render/exr.rs.
#pragma once
#include "base/vec.h"
#include "file/bytes.h"

bool exr_is(const void *bytes, size_t n);
/// How wide it is, how high, and its light, row by row from the top. One wider than 4096 is averaged down as it is read.
bool exr_read(Mem *m, const void *bytes, size_t n, size_t *wide, size_t *high, V3s *px, Wrong *w);
/// A picture as OpenEXR: red, green and blue as halves, sixteen lines a block, zipped. Its rows are all that is in `px`.
void exr_write(Mem *m, size_t wide, size_t high, const V3s *px, unsigned threads, Bytes *out);
