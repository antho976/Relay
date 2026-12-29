#include "ask/call.h"
#include "far/things.h"

struct AfarKeep { AskTool tool; AskThings *all; Mem *m; };
AfarKeep *afar_things(Mem *m, const void *maker, void *bodies, const RRecipe *of, unsigned threads) {
    size_t cap = 0;
    AfarKeep *k = mem_grow(m, NULL, &cap, 1, sizeof *k);
    k->tool = (AskTool){.root = ".", .maker = maker, .threads = threads};
    k->m = m;
    k->all = ask_things(m, &k->tool, of, bodies);
    return k;
}
const SceneTables *afar_tables(const AfarKeep *k) { return ask_tables(k->all); }
/// The strips of its hair, its cloth and its leaves are there in part; so is what is painted on a sheet with holes.
static float leafy(const Mesh *of, const Materials *mats) {
    const Layer *l = mesh_layer(of, "mat");
    float all = 0.f, open = 0.f;
    for (size_t f = 0; f < faces_of(of); f++) {
        const uint32_t k = l && l->data.kind == OF_U32 ? AT(l->data.u32, f) : 0;
        const float a = len(face_way(of, f));
        all += a;
        if (k < mats->n && mats->p[k].holes != HOLES_NONE) open += a;
    }
    return all > 0.f ? open / all : 0.f;
}
bool afar_thing(AfarKeep *k, const char *name, const char *clip, AfarThing *out, const char **why) {
    const DrawModel *model;
    *out = (AfarThing){.name = name};
    if (!ask_thing(k->all, name, clip, &model, &out->mats, why)) return false;
    out->model = model;
    out->mesh = model->mesh;
    out->leafy = leafy(&out->mesh, &out->mats);
    for (size_t i = 0; i < out->mats.n; i++) for (int c = 0; c < 3; c++) out->glow = mostf(out->glow, out->mats.p[i].emit.c[c]);
    if (faces_of(&out->mesh) < 1) { *why = ask_say(k->m, "%s has no triangles", name); return false; }
    return true;
}
static int which(const DrawModel *a, const char *clip) { for (size_t i = 0; clip && i < a->clips.n; i++) if (!strcmp(a->clips.p[i].name, clip)) return (int)i; return -1; }
float afar_clip(const AfarThing *t, const char *clip, bool *round) {
    const DrawModel *a = t->model;
    const int i = which(a, clip);
    if (i < 0) return 0.f;
    *round = a->clips.p[i].round;
    return a->clips.p[i].length;
}
bool afar_posed(const AfarThing *t, Mem *m, const char *clip, float time, Mesh *out) {
    const DrawModel *a = t->model;
    const int i = which(a, clip);
    if (i < 0 || !a->body || !a->body->mesh) return false;
    return a->body->mesh(a->of, m, (DrawPose){i, time, 0.f}, out);
}
