#include "graft/graft.h"
#include "call/lists.h"

extern const char *const LETTER_FONTS[3];            // model/model.h, whose shapes have the names of the recipe's

CallList call_list_of(CallListOf which) {
    switch (which) {
        case LIST_PLACES: return (CallList){hide_WORDS, HIDE_WORDS};
        case LIST_FLAT: return (CallList){hide_FLAT, HIDE_FLAT};
        case LIST_BANDS: return (CallList){hide_BANDS, HIDE_BANDS};
        case LIST_FACES: return (CallList){hide_FACES, HIDE_FACES};
        case LIST_FONTS: return (CallList){LETTER_FONTS, sizeof LETTER_FONTS / sizeof *LETTER_FONTS};
    }
    return (CallList){0};
}
bool call_horn_kind(size_t i, const char **name, double usual[4]) {
    if (i >= GRAFT_KINDS) return false;
    const GraftKind *k = &graft_KINDS[i];
    *name = k->name;
    usual[0] = k->long_, usual[1] = k->thick, usual[2] = k->bend, usual[3] = k->lean;
    return true;
}
bool call_crust_kind(size_t i, const char **name, double usual[2]) {
    if (i >= GRAFT_CRUSTS) return false;
    *name = graft_CRUSTS[i].name;
    usual[0] = graft_CRUSTS[i].size, usual[1] = graft_CRUSTS[i].thick;
    return true;
}
bool call_on_skin_place(Text at) { return graft_placed(at); }
