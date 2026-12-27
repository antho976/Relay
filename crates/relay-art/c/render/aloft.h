// A sky and its air told to an engine, all in Unreal's own numbers (centimetres, Y the other way), and in its own light: what is 1 bright
// here is a candela a square metre there. The C of src/render/aloft.rs.
#pragma once
#include "file/json.h"
#include "render/sky.h"

/// All of it round about as an OpenEXR picture, `wide` across (an even number), the middle column +Y, without the sun's disc.
void aloft_picture(Mem *m, const Weather *w, size_t wide, unsigned threads, Bytes *out);
/// What an engine has to know of it. `low`: the lowest ground, where mist lies when nobody said how high; `sunlit`: how much of the low
/// air the sun reaches, on the whole and before it.
void aloft_told(JsonOut *o, const Weather *w, float low, const float sunlit[2]);
