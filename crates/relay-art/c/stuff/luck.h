// `luck` of src/groom/mod.rs in C.
#pragma once
#include <stdint.h>

/// A number from 0 to 1 that is always the same for the same three.
static inline float luck_of(uint32_t seed, uint32_t i, uint32_t k) {
    uint32_t h = seed * 0x9e3779b1u ^ i * 0x85ebca77u ^ k * 0xc2b2ae3du;
    h = (h ^ h >> 15) * 0x2c1b3c6du;
    h = (h ^ h >> 12) * 0x297a2d39u;
    return (float)(h ^ h >> 15) / 4294967296.f;
}
