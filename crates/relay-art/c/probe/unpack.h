// Numbers packed by meshoptimizer inside a .glb, unpacked.
#pragma once
#include "file/bytes.h"

/// `count` rows of `wide` bytes, put at the end of `out`. `mode`: ATTRIBUTES, TRIANGLES or INDICES; `filter`: NONE, OCTAHEDRAL, QUATERNION, EXPONENTIAL or
/// COLOR. NULL or why not, and then what was put there means nothing.
const char *probe_unpack(Mem *m, const uint8_t *p, size_t n, const char *mode, const char *filter, size_t count, size_t wide_, Bytes *out);
