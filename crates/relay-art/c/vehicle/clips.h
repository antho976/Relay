// What moves.c and wreck.c have for the vehicles of other files: a clip begun, bones turned and moved in it; sheet pushed in, parts gone.
#pragma once
#include "vehicle/coat.h"

typedef struct { Mem *mem; const Craft *craft; RClipRecipes out; RSpan span; } Clips;
typedef struct { double t; D3 rot, at; } Rock;
LIST(Rock, Rocks);
void moves_clip(Clips *k, const char *name, double seconds, bool looped);
/// Turned about its own hinge: (seconds, degrees). Nothing is done for a bone it has not.
void moves_turn(Clips *k, const char *bone, D2s at, REase how);
void moves_both(Clips *k, const char *bone, D2s at, REase how);          // on `_l` and `_r`
void moves_spin(Clips *k, const char *bone, double seconds, double times);
/// Moved by so much: (seconds, how far along x, y, z).
void moves_shift(Clips *k, const char *bone, D4s at);
void moves_rock(Clips *k, const char *bone, Rocks at);
void moves_keys(Clips *k, const char *bone, RKeyAts all);
const VehicleBone *moves_bone(const Clips *k, const char *name);
/// Its wheels rolled three times in two seconds over bumps, and steered as moves_steer does.
void moves_rolls(Clips *k, double body);
/// Its front wheels steered, each about its own middle of the turn, and its steering wheel.
void moves_steer(Clips *k);

/// Something that ran into it: where, how wide, which way and how far it pushed.
typedef struct { D3 at; double r; D3 push; } Blow;
LIST(Blow, Blows);
/// How much lower it stands at a place, by x and y.
typedef double (*Lower)(double x, double y);
#define WRECK_ON(m) (1u << (m))
void wreck_hit(Craft *b, uint64_t seed, Blows blows);
void wreck_turn(Craft *b, const char *bone, const D3 *about, double deg);   // `about` NULL: its own hinge
void wreck_put(Craft *b, const char *bone, Stand from, Stand to);         // what is on a bone, from one place to another
void wreck_gone(Craft *b, const char *bone, Stuff of);                      // NO_STUFF: all that is on it
void wreck_hole(Craft *b, uint64_t seed, unsigned stuffs, D3 at, double r);
void wreck_glass(Craft *b, uint64_t seed, double share);
void wreck_sink(Craft *b, Lower f);
void wreck_lay(Craft *b, double over, double fore);
