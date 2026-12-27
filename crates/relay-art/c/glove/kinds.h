// The kinds of gloves there are and their measures (src/rig/glove.rs `KINDS`). Plain data, as shoe/kinds.h.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/// How it ends on the arm: the glove itself, hemmed; a stiff cuff that opens like a funnel; a knitted one.
typedef enum { GLOVE_HEM, GLOVE_FLARED, GLOVE_RIBBED } GloveEnd;
/// What a kind is before a word of it is said again. Lengths are those of a palm of 8.6 cm.
typedef struct {
    const char *name, *also[3];                                      // other names it goes by, NULL after the last
    float thick, cuff, flare, fingers;
    GloveEnd end;
    bool mitt, pads;                                                 // mitt: one pouch for four fingers
    uint32_t straps;
} GloveKind;
enum { GLOVE_KINDS = 5 };
extern const GloveKind glove_KINDS[GLOVE_KINDS];
/// The kind of that name, any of its names; NULL: there is none.
const GloveKind *glove_kind(const char *name);
