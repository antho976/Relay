// A sky and its air told to an engine: the picture of it, its sun, and what its fog has to be for things to fade there as they do here. All
// in Unreal's own numbers (centimetres, Y the other way), and in its own light: what is 1 bright here is a candela a square metre there, so
// nothing has to be weighed by eye. The C of src/render/aloft.rs.
#pragma once
#include "file/json.h"
#include "render/sky.h"

/// All of it round about as an OpenEXR picture, `wide` across, the middle column +Y, without the sun's disc.
void aloft_picture(Mem *mem, const Weather *w, size_t wide, unsigned threads, Bytes *out);
/// What an engine has to know of it. `low`: the lowest ground, where mist lies when nobody said how high; `sunlit`: how much of what is seen
/// the sun reaches, and of what lies towards it.
void aloft_told(const Weather *w, float low, const float sunlit[2], JsonOut *o);
