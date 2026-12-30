// What a thing breaks as, by name: read by the recipe's side too, which knows no solids.
#pragma once
#include <string.h>
#include <stdbool.h>

typedef enum { CRACK_ANY = -1, CRACK_GLASS, CRACK_WOOD, CRACK_STONE, CRACK_BRICK, CRACK_PLASTER, CRACK_SHEET, CRACK_STUFFS } CrackStuff;
static const char *const crack_stuffs[CRACK_STUFFS] = {"glass", "wood", "stone", "brick", "plaster", "sheet"};
static inline bool crack_stuff(const char *said, size_t n, CrackStuff *out) {
    for (int i = 0; i < CRACK_STUFFS; i++) if (n == strlen(crack_stuffs[i]) && !memcmp(said, crack_stuffs[i], n)) { *out = (CrackStuff)i; return true; }
    return false;
}
