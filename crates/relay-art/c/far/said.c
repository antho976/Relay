// What an engine is told of what stands for others: an entry of the manifest, and of the file's own extras for Godot.
#include "far/said.h"

static Tree *three(Mem *m, V3 v) { float x[3]; for (int k = 0; k < 3; k++) x[k] = roundf(v.c[k] * 1e5f) / 1e5f; return jot_reals32(m, x, 3); }
static Tree *fine(Mem *m, float x) { return jot_real32(m, roundf(x * 1e5f) / 1e5f); }
Tree *afar_said(Mem *m, const RAssetRecipe *a, const Mesh *mesh) {
    static const char *const IS[] = {[RSTAND_IMPOSTOR] = "impostor", [RSTAND_CARDS] = "cards", [RSTAND_TURNING] = "turning", [RSTAND_WHOLE] = "whole"};
    AfarFacts f;
    if (!afar_facts(a, mesh, &f)) return NULL;
    Tree *v = jot_object(m), *of = jot_list(m), *saves = jot_object(m);
    jot_set(m, v, "is", jot_words(m, jot_t(IS[f.is])));
    // Whose far version it is; of a whole also where each stands in it, in the recipe's metres.
    for (size_t i = 0; i < a->stand->of.n; i++) {
        const RStandOf *o = &a->stand->of.p[i];
        if (f.is != RSTAND_WHOLE) { jot_push(m, of, jot_words(m, o->name)); continue; }
        Tree *one = jot_object(m), *at = jot_list(m), *rot = jot_list(m);
        for (int k = 0; k < 3; k++) { jot_push(m, at, jot_real(m, o->at.c[k])); jot_push(m, rot, jot_real(m, o->rot.c[k])); }
        jot_set(m, one, "asset", jot_words(m, o->name));
        jot_set(m, one, "at", at);
        jot_set(m, one, "rot", rot);
        if (o->scale != 1.) jot_set(m, one, "scale", jot_real(m, o->scale));
        jot_push(m, of, one);
    }
    jot_set(m, v, "of", of);
    const Text bare = a->name.n > 3 && !memcmp(a->name.p, "SM_", 3) ? (Text){a->name.p + 3, a->name.n - 3} : a->name;
    jot_set(m, v, "material", jot_say(m, "M_%.*s", (int)bare.n, bare.p));
    jot_set(m, v, "metres", fine(m, f.metres));
    if (f.glow > 0.f) jot_set(m, v, "glow", fine(m, f.glow));
    if (f.leafy > .3f) jot_set(m, v, "through", fine(m, .35f * f.leafy));
    if (f.is == RSTAND_IMPOSTOR || f.is == RSTAND_TURNING) {
        jot_set(m, v, "views", jot_whole(m, f.views));
        jot_set(m, v, "wide", jot_whole(m, f.wide));
        jot_set(m, v, "cell", jot_reals32(m, f.cell.c, 2));
        jot_set(m, v, "mid", three(m, f.mid));
        jot_set(m, v, "reach", fine(m, f.reach));
        if (f.is == RSTAND_IMPOSTOR) jot_set(m, v, "all", jot_bool(m, f.all));
        else {
            jot_set(m, v, "high", fine(m, f.high));
            jot_set(m, v, "tilt", fine(m, f.tilt));
            jot_set(m, v, "frames", jot_whole(m, f.frames));
            jot_set(m, v, "seconds", fine(m, f.seconds));
        }
    }
    const bool one = f.is == RSTAND_IMPOSTOR || f.is == RSTAND_TURNING;
    jot_set(m, saves, "tris", jot_list(m));
    jot_push(m, jot_there(saves, "tris"), jot_whole(m, f.tris));
    jot_push(m, jot_there(saves, "tris"), jot_whole(m, one ? 2 : (int64_t)faces_of(mesh)));
    jot_set(m, saves, "draws", jot_list(m));
    jot_push(m, jot_there(saves, "draws"), jot_whole(m, f.draws));
    jot_push(m, jot_there(saves, "draws"), jot_whole(m, 1));
    jot_set(m, saves, "outline", fine(m, f.outline));
    jot_set(m, saves, "color", fine(m, f.color));
    jot_set(m, v, "saves", saves);
    return v;
}
