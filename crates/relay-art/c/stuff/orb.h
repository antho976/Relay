// An eye (c/globe) as a recipe has it: its numbers in a description, its paint, and the clear stuff that lies over it.
#pragma once
#include "recipe/recipe.h"
#include "globe/globe.h"

/// Whoever draws takes a glass with this word in its name for the clear of an eye (render/material.h).
#define ORB_CLEAR "Cornea"
GlobeEye stuff_globe(const RGlobes *of);
RGlobes stuff_globes(Mem *m, const GlobeEye *e, const GlobeStand *at, size_t n);
/// Its one coat.
RLayers stuff_globe_paint(Mem *m, const RGlobes *of);
RStuff stuff_cornea(Text name, D3 back, RSpan span);
