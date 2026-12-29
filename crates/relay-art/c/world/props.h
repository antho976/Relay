// Things that stand in rooms, yards and streets, each file its own kind.
#pragma once
#include "world/in.h"

size_t wares_parts(Text what);
Mesh wares_mesh(Mem *m, const RProp *s, uint8_t part, uint8_t level);
void wares_nail(Works *w, size_t part, D3 at, D3 way, double r);  // a round head standing out of a face that looks to `way`
/// A bar through places, smooth round and closed at its ends: `r` how thick it is at a share of its places.
void wares_cord(Works *w, size_t part, D3s p, double (*r)(const void *of, double t), const void *of, size_t seg, bool run);
// yard.c, tent.c, sign.c
void yard_sack(Works *w, const RProp *s);
void yard_cart(Works *w, const RProp *s);
void tent_pitch(Works *w, const RProp *s);
void sign_hang(Works *w, const RProp *s);
void sign_post(Works *w, const RProp *s);
