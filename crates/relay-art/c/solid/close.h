// What a close look at a sculpted thing sees of it (Makers.close in solid.h): apart, for who knows recipes and no solids.
#pragma once
#include "base/vec.h"

/// A close look: what a frame shows lies on the inner side of its four planes, dot(n, p) >= d. `of`: the clay that is made for it alone, no farther than its frames go and `fine` between points;
/// any other is made as ever.
typedef struct { V3 n[4]; float d[4]; } SolidFrame;
typedef struct { const void *of; const SolidFrame *p; size_t n; float fine; } SolidClose;
