// The kinds of gloves, as src/rig/glove.rs has them.
#include "glove/kinds.h"
#include <string.h>

const GloveKind glove_KINDS[GLOVE_KINDS] = {
    {"fitted", {"glove", "leather", "dress"}, 0.0012f, 0.042f, 0.002f, 1.f, GLOVE_HEM, false, false, 0},
    {"fingerless", {"half", "archer"}, 0.0013f, 0.036f, 0.002f, 0.42f, GLOVE_HEM, false, false, 0},
    {"work", {"combat", "riding"}, 0.0020f, 0.050f, 0.004f, 1.f, GLOVE_HEM, false, true, 1},
    {"gauntlet", {"cuffed", "long"}, 0.0016f, 0.125f, 0.032f, 1.f, GLOVE_FLARED, false, false, 0},
    {"mitten", {"mitt", "winter"}, 0.0042f, 0.060f, 0.001f, 1.f, GLOVE_RIBBED, true, false, 0},
};
const GloveKind *glove_kind(const char *name) {
    for (size_t i = 0; i < GLOVE_KINDS; i++) {
        const GloveKind *k = &glove_KINDS[i];
        if (!strcmp(k->name, name)) return k;
        for (size_t j = 0; j < 3; j++) if (k->also[j] && !strcmp(k->also[j], name)) return k;
    }
    return NULL;
}
