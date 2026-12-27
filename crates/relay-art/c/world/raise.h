// What land.c says to terrain.c.
#pragma once
#include "world/course.h"

float land_fbm(float x, float y, uint32_t octaves, uint32_t seed);
Floats land_grown(Mem *m, Floats h, size_t n, size_t to, unsigned threads);      // the same map with so many places a side
float land_crag(const RLand *l);                                                 // how broken the rock of what is steep is there
