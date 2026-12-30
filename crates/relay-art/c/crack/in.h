// What the files of this part share.
#pragma once
#include "crack/crack.h"
#include "stages/in.h"

/// A piece of sheet that was torn off: how it curls along `along`, out to `up`.
typedef struct { D3 mid, up, along; double size, curl; uint64_t seed; } Bent;
D3 crack_curled(const void *of, D3 p);
#ifndef TAU_
#define TAU_ 6.283185307179586
#endif
/// 0 to 1 by two numbers, the same each time.
static inline double hash_unit(uint64_t seed, uint64_t k) { return (double)(stirred(seed + k * 0xC2B2AE3D27D4EB4Fu) >> 11) / 9007199254740992.; }
static inline size_t most_u(size_t a, size_t b) { return a > b ? a : b; }
static inline size_t least_u(size_t a, size_t b) { return a < b ? a : b; }
