// What c/hide, c/graft and c/model know the names of, as the calls of flesh.c ask for them: their headers and c/call's do not go together,
// for the pictures' own fields and shapes have the names of the recipe's.
#pragma once
#include "star/star.h"

typedef struct { const char *const *p; size_t n; } CallList;
typedef enum { LIST_PLACES, LIST_FLAT, LIST_BANDS, LIST_FACES, LIST_FONTS } CallListOf;
CallList call_list_of(CallListOf which);
/// Kinds of horns and of crusts, by their number; false: there are no more. usual: long, thick, bend and lean of a horn; size and thick of a crust.
bool call_horn_kind(size_t i, const char **name, double usual[4]);
bool call_crust_kind(size_t i, const char **name, double usual[2]);
bool call_on_skin_place(Text at);                    // rig::graft::placed
