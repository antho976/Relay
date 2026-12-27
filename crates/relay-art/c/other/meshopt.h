// The one thing used of meshoptimizer: a mesh with fewer triangles. meshopt.cpp takes its code in.
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
enum { THIN_ABSOLUTE = 4, THIN_PERMISSIVE = 32 };          // what `options` is put together of
enum { THIN_LOCK = 1, THIN_PROTECT = 2 };                  // of a point: it stays; the seam it is on stays
typedef struct {
    const uint32_t *index; size_t corners;                  // each below `points`
    const float *at; size_t points;                         // three a point
    const float *wears, *weights; size_t each;              // `each` numbers a point, up to 32; none: NULL, NULL, 0
    const uint8_t *held;                                    // a byte a point
    size_t aim; float error; uint32_t options;              // `aim` is no more than there are corners
} Thin;
/// Writes the corners that are left to `to`, which has room for all there were; how many.
size_t meshopt_thin(uint32_t *to, const Thin *t);
#ifdef __cplusplus
}
#endif
