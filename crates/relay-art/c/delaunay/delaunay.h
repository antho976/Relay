// Points in a plane joined to triangles, none of which has another point in its circle: the C of the crates delaunator 1.1.0 and,
// of robust 1.2.0, what it asks. Points that lie alike far from the middle are taken in the order the Rust's `sort_unstable_by`
// (core of 1.100) leaves them in, which decides between answers that are as good.
#pragma once
#include "base/vec.h"

/// Three places in `at` a triangle; none when all lie on one line.
Tris delaunay_of(Mem *mem, D2s at);
/// Above 0 when the three turn counter-clockwise, below when clockwise, 0 only when they are on one line.
double delaunay_side(D2 a, D2 b, D2 c);

typedef struct { size_t i; double d; } Far;
LIST(Far, Fars);
/// By `d`, the order of what is alike as the Rust leaves it.
void delaunay_sort(Fars f);
