// The pictures of hair among those of a figure. By itself: what is said of a paint cannot stand beside a recipe's words.
#pragma once
#include "fig/maps.h"
#include "groom/pics.h"
#include "paint/sheet.h"

/// A set of its own for what groom_cards or groom_pelt made: its material, pictures, their size and of how many drawings.
Maps groom_maps(Mem *m, const char *mat, GroomPics files, uint32_t size, size_t drawings);
/// Put with the pictures a figure has, NULL for none.
const Maps *groom_maps_with(Mem *m, const Maps *had, const Maps *more);
/// The pictures its recipe painted it with, not those of its hair; NULL for none. hairy: the materials that are hair.
const Maps *groom_maps_bare(Mem *m, const Maps *all, Words hairy);
/// All that a figure is painted with, as c/paint has it; NULL for nothing.
const Maps *groom_maps_drawn(Mem *m, const FigMaps *of);
float groom_maps_mb(const Maps *all, Words hairy);               // what those of its hair take on a graphics card
