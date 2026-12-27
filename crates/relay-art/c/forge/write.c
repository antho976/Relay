#include "forge/write.h"

const char *forge_written(void *of, Mem *m, const char *text, double size, const char *font, double spacing, double align, double wide, void *out) {
    const ForgeWriter *w = of; Letters l = {0};
    Why why = letter_written(m, text, size, font, spacing, align, wide, w->fonts, w->flat, &l);
    memcpy(out, &l, sizeof l);
    return why;
}
