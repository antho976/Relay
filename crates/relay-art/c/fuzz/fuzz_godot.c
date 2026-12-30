// A model from elsewhere set down for Godot (godot/godot.c): the pictures taken out of it, a material for each slot, and the same of its sparser copies.
#include "fuzz/fuzz_glb.h"
#include "godot/godot.h"
#include "probe/pack.h"
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    Mem m;
    mem_open(&m);
    Bytes b = {0};
    bytes_put(&m, &b, p, n);
    // As it comes: a model that somebody bought is written as it is, whatever is in it.
    GodotKit *k = godot_kit(&m, "/nowhere", "fuzz.star");
    GodotFiles out = {0}, all = {0};
    Words gone = {0};
    GodotModel one = {.name = "SM_One", .glb = &b};
    if (n % 3) PUSH(&m, one.far, ((GodotFile){"SM_One_LOD1.glb", b}));
    const Tree *wears = godot_model(k, &one, &out);
    const Tree *told = godot_done(k, true, &all, &gone);
    if (!wears || !told) give_up("nothing is told");
    for (size_t i = 0; i < out.n; i++) { LOOK(out.p[i].b); if (!out.p[i].name || strchr(out.p[i].name, '/')) give_up("a file elsewhere"); }
    for (size_t i = 0; i < all.n; i++) { LOOK(all.p[i].b); if (!all.p[i].name || strstr(all.p[i].name, "..") || *all.p[i].name == '/') give_up("a file elsewhere"); }
    mem_close(&m);
    return 0;
}
