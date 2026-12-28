// How a cloth of an asset's part fell, and what is wrong with it: ClothSaid of cut.h for those who have solid.h, whose names clash with that one's.
#pragma once
#include "base/safe.h"

typedef struct { const char *message, *fix; bool bad; } ClothWrong;
LIST(ClothWrong, ClothWrongs);
typedef struct { size_t part, points, crossings; double seconds, speed_mm, stretch, inside_mm; bool settled; ClothWrongs wrong; } ClothTold;
LIST(ClothTold, ClothTolds);
