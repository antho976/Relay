// The pictures built into the program: assets/ground, packed by its make.py.
#pragma once
#include <stddef.h>

typedef struct { const unsigned char *p; size_t n; } StuffFile;
extern const StuffFile stuff_ground, stuff_leaves, stuff_shoots;
