// The fine tiles of a painted set (stuff/grain.h) as a material asks for them.
#pragma once
#include "render/material.h"
#include "stuff/grain.h"

/// `coats`: the tiles that are a coat over something else, a bit each (fx/char.rs, `tiles`): a fire asks what is under one.
typedef struct { const GrainLaid *laid; uint64_t coats; } FineGrain;
/// Keeps `g`. `by`: how many times the set goes over one of the mesh's UVs.
GrainAt fine_grain(const FineGrain *g, float by);
