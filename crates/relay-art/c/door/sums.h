// The library of c/sums, which relay_art.py loads: the finished program has it in it (art/main.c) and says so when it begins; before that it is empty.
#pragma once
#include <stddef.h>
typedef struct { const char *p; size_t n; } DoorSums;
extern DoorSums door_sums;
