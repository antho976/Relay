#pragma once
#include "base/vec.h"
/// A flat place something can stand on: its corners, its height, and how high it is free above it (9 where nothing is).
typedef struct { D2 lo, hi; double z, high; } GoodsTop;
LIST(GoodsTop, GoodsTops);
/// Those of a closed thing, given as its triangles: each board of a shelf, the top of a table, the seat of a chair. The lowest first.
void goods_tops(Mem *m, const Tri3s *of, GoodsTops *out);
