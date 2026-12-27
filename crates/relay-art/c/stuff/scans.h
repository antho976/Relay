// What there is to know of a scan (scan.h) without reading it as a picture: for who writes recipes' coats.
#pragma once
#include "base/vec.h"

/// Which one it is by its name, -1 for none; how many metres of the real thing it goes across; how rough it is on the whole (0.85 of none).
int scan_number(const char *word);
double scan_metres(int number);
double scan_rough(int number);
/// Its own colour on the whole, as light.
D3 scan_usual(int number);
