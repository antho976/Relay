// Drawings by a name for shields, banners, seals and coins (charges.c).
#pragma once
#include "call/in.h"

enum { CALL_CHARGES = 12 };
extern const char *const call_CHARGES[CALL_CHARGES];
/// The loops of one, from -1 to 1. False: there is none of that name.
bool call_charge(Star *s, Text name, RD2sList *out);
