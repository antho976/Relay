// An eye (c/globe) as a recipe has it: its numbers in a description, its paint, and the clear stuff that lies over it.
#pragma once
#include "recipe/recipe.h"
#include "globe/globe.h"

GlobeEye stuff_globe(const RGlobes *of);
RGlobes stuff_globes(Mem *m, const GlobeEye *e, const GlobeStand *at, size_t n);
/// Its one coat.
RLayers stuff_globe_paint(Mem *m, const RGlobes *of);
/// One that grew on a body of flesh (f.eye(), "eyeball"): yellow unless said, and red with veins.
GlobeEye stuff_flesh_eye(RD3Opt color);
/// Of f.eye(): whose it is, and what the clear skin before it is called.
GlobeEye stuff_grown_eye(const RGraftEye *e);
Text stuff_grown_clear(Mem *m, const RGraftEye *e);
/// `deep`: metres from its top to the iris. Another program bends the light by that much of it.
RStuff stuff_cornea(Text name, D3 back, double deep, RSpan span);
