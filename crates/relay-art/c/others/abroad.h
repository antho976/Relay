// A .glb of ours made whole for whoever opens it: Blender, three.js, Babylon, a viewer, a shop. What goes to a game leaves much to the game: pictures lie beside the model, a
// material is a name that the engine knows, the colours of the points hold wear and dirt for its shader, hulls stand among the nodes. Any other program shows that as it is
// written: a white or a blue and green thing in a box. Here all of it is said as glTF has it, and nothing is asked of anybody.
#pragma once
#include "file/bytes.h"
#include "tree/tree.h"

enum { ABROAD_COLOR, ABROAD_NORMAL, ABROAD_ORM, ABROAD_GLOW, ABROAD_PICTURES };
/// The pictures of one material, PNG, green up in the normal one; `p` null for what there is not.
typedef struct {
    const char *material;            // with or without M_, T_, SM_ or SK_ before it
    bool over;                       // a sheet of marks, seen through where none of them is
    double metres;                   // it repeats, and goes over so many metres where a UV goes over one; 0: it is laid out for its model
    struct { const uint8_t *p; size_t n; } pic[ABROAD_PICTURES];
} AbroadSheet;
/// What a material's name alone says of it (service_guess).
typedef void (*AbroadGuess)(Text name, float color[3], float *metal, float *rough, float *glass);
/// NULL, and `out` is the file; or why it cannot be read.
const char *abroad_glb(Mem *m, const void *glb, size_t n, const AbroadSheet *sheets, size_t n_sheets, AbroadGuess guess, Bytes *out);
