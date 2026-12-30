// What a recipe reads from the worktree, whatever lies there, through the whole call: a model for a solid and with its look, a body, a clip, weights, a table of
// a face, pictures and paint of a maker's own (make/files.c and all behind it). The first byte says which file it is and which recipe comes upon it. The
// readers have targets of their own; what is made of a file that was read, bodies fitted, clips laid on others, is reached here alone.
#define OWN_CHANGES
#include "fuzz/fuzz_file.h"
#include "fuzz/fuzz_work.h"
#define SOLID "a = Asset(\"SM_In\")\n"
#define BONES "f = Figure(\"SK_In\")\nf.bone(\"root\").bone(\"pelvis\", \"root\", at=(0, 0, 1)).bone(\"head\", \"pelvis\", at=(0, 0, 1.5))\nf.add(solid.box((.3, .2, .6), at=(0, 0, 1.2)), \"Oak\", bone=\"pelvis\")\n"
static const struct { const char *file, *recipe, *ask; } INS[] = {
    {"in.glb", SOLID "a.add(solid.file(\"in.glb\"), \"Oak\")\na.done()\n", "\"op\":\"build\",\"recipe\":\"in.star\""},
    {"in.fbx", SOLID "a.add(solid.file(\"in.fbx\"), \"Oak\")\na.done()\n", "\"op\":\"build\",\"recipe\":\"in.star\""},
    {"in.glb", SOLID "a.add(solid.adopt(\"in.glb\"), \"Oak\")\na.texture({\"Oak\": tex.adopt(\"in.glb\")}, size=64)\na.done()\n", "\"op\":\"build\",\"recipe\":\"in.star\""},
    {"in.glb", "f = Figure(\"SK_In\").base(\"in.glb\")\nf.done()\n", "\"op\":\"build\",\"recipe\":\"in.star\""},
    {"in.glb", "f = Figure(\"SK_In\").base(\"in.glb\", bones=\"fit\")\nf.done()\n", "\"op\":\"rig\",\"path\":\"in.star\""},
    {"in.fbx", "f = Figure(\"SK_In\").base(\"in.fbx\")\nf.done()\n", "\"op\":\"rig\",\"path\":\"in.star\""},
    {"in.glb", "f = Figure(\"SK_In\").base(\"body.fbx\")\nf.clip(\"Own\").use(\"in.glb\")\nf.done()\n", "\"op\":\"build\",\"recipe\":\"in.star\""},
    {"in.fbx", "f = Figure(\"SK_In\").base(\"body.fbx\")\nf.clip(\"Own\").use(\"in.fbx\")\nf.done()\n", "\"op\":\"build\",\"recipe\":\"in.star\""},
    {"in.csv", "f = Figure(\"SK_In\").base(\"body.fbx\")\nf.clip(\"Own\", 1).capture(\"in.csv\")\nf.done()\n", "\"op\":\"build\",\"recipe\":\"in.star\""},
    {"in.npz", SOLID "a.add(solid.box((.2, .2, .1)), \"Oak\")\na.texture({\"Oak\": tex.own(\"in.npz\")}, size=64)\na.done()\n", "\"op\":\"build\",\"recipe\":\"in.star\""},
    {"in.png", SOLID "a.add(solid.box((.2, .2, .1)), \"Oak\")\na.texture({\"Oak\": tex.picture(\"in.png\", at=(0, 0, .05), size=.1)}, size=64)\na.done()\n", "\"op\":\"build\",\"recipe\":\"in.star\""},
    {"in.jpg", SOLID "a.add(solid.box((.2, .2, .1)), \"Oak\")\na.texture({\"Oak\": tex.picture(\"in.jpg\", at=(0, 0, .05), size=.1)}, size=64)\na.done()\n", "\"op\":\"build\",\"recipe\":\"in.star\""},
    {"in.npz", SOLID "a.add(solid.file(\"in.npz\"), \"Oak\")\na.done()\n", "\"op\":\"build\",\"recipe\":\"in.star\""},
    {"in.gltf", SOLID "a.add(solid.file(\"in.gltf\"), \"Oak\")\na.done()\n", "\"op\":\"check\",\"path\":\"in.star\""},
    {"in.glb", BONES "f.weights(\"in.glb\")\nf.add(solid.box((.1, .1, .1), at=(0, 0, 1.6)), \"Oak\")\nf.done()\n", "\"op\":\"build\",\"recipe\":\"in.star\""},
    {"in.hdr", NULL, "\"op\":\"render\",\"path\":\"crate.star\",\"of\":[\"SM_Pole\"],\"size\":16,\"samples\":1,\"env\":\"in.hdr\""},
    {"in.exr", NULL, "\"op\":\"render\",\"path\":\"crate.star\",\"of\":[\"SM_Pole\"],\"size\":16,\"samples\":1,\"env\":\"in.exr\",\"background\":\"env\""},
    {"in.png", NULL, "\"op\":\"render\",\"path\":\"crate.star\",\"of\":[\"SM_Pole\"],\"size\":16,\"samples\":1,\"mats\":{\"*\":{\"color_map\":\"in.png\",\"normal_map\":\"in.png\"}},\"beside\":\"in.png\""},
    {"in.fbx", NULL, "\"op\":\"film\",\"path\":\"in.fbx\",\"size\":24,\"frames\":2"},
    {"in.fbx", NULL, "\"op\":\"convert\",\"path\":\"in.fbx\",\"out\":\"other.glb\""},
    {"in.png", NULL, "\"op\":\"convert\",\"path\":\"in.png\",\"out\":\"other.ktx2\""},
    {"in.glb", NULL, "\"op\":\"convert\",\"path\":\"in.glb\",\"out\":\"other.glb\",\"small\":\"prop\",\"side\":256"},
    {"in.glb", NULL, "\"op\":\"query\",\"path\":\"in.glb\",\"recipe\":\"in.glb\",\"q\":{\"bbox\":\"in\"}"},
    // New ones go to the end: what was found is known by its number.
    {"in.glb", SOLID "a.add(solid.file(\"in.glb\"), \"Oak\")\na.box((.1, .1, .1), (2, 0, 0), \"Glass\")\na.done(collide=\"hull\", lods=[.5])\nput(a, (1, 0, 0))\nput(a, (3, 0, 0), 30)\n", "\"op\":\"convert\",\"path\":\"in.star\",\"out\":\"all.glb\""},
    {"in.glb", SOLID "a.add(solid.file(\"in.glb\"), \"Oak\")\na.done(collide=\"mesh\")\n", "\"op\":\"export\",\"recipe\":\"in.star\",\"dir\":\"out\",\"engine\":\"any\",\"force\":true"},
    {"in.glb", SOLID "a.add(solid.adopt(\"in.glb\"), \"Oak\")\na.texture({\"Oak\": tex.adopt(\"in.glb\")}, size=64)\na.done()\n", "\"op\":\"export\",\"recipe\":\"in.star\",\"dir\":\"out\",\"engine\":\"godot\",\"force\":true"},
    {"in.obj", SOLID "a.add(solid.file(\"in.obj\"), \"Oak\")\na.done()\n", "\"op\":\"review\",\"path\":\"in.star\",\"asset\":\"SM_In\""},
    {"in.ply", SOLID "a.add(solid.file(\"in.ply\"), \"Oak\")\na.done()\n", "\"op\":\"check\",\"path\":\"in.star\""},
    {"in.npz", SOLID "a.add(solid.file(\"in.npz\"), \"Oak\")\na.texture(size=64)\na.done()\n", "\"op\":\"query\",\"recipe\":\"in.star\",\"q\":{\"texels\":\"SM_In\",\"to\":\"w/t.npz\"}"},
    {"in.glb", "f = Figure(\"SK_In\")\nf.add(solid.file(\"in.glb\"), \"Skin\")\nf.rig()\nf.done()\n", "\"op\":\"rig\",\"path\":\"in.star\""},
    {"in.glb", SOLID "a.add(solid.file(\"in.glb\"), \"Oak\")\na.done()\nfar.impostor(a, size=64)\nfar.cards(a, size=64)\n", "\"op\":\"build\",\"recipe\":\"in.star\""},
    {"in.glb", NULL, "\"op\":\"render\",\"path\":\"in.glb\",\"of\":\"in.glb\",\"size\":16,\"samples\":1,\"mats\":{\"*\":{\"glass\":true,\"ior\":1.4,\"depth\":0.1}}"},
    {"in.npz", NULL, "\"op\":\"view\",\"path\":\"in.npz\",\"size\":24"},
    {"in.stl", NULL, "\"op\":\"convert\",\"path\":\"in.stl\",\"out\":\"other.glb\""},
    {"in.obj", NULL, "\"op\":\"view\",\"path\":\"in.obj\",\"size\":24,\"overlay\":\"all\""},
};
enum { INS_ = sizeof INS / sizeof *INS };
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    if (most_ < 2) return n;
    if (!n) { p[0] = (uint8_t)(seed % INS_); return 1; }
    if (seed % 61 == 1) {                                                 // the same in another recipe that reads such a file
        const char *end = strrchr(INS[p[0] % INS_].file, '.');
        for (size_t i = 0, at = seed / 61; i < INS_; i++) if (!strcmp(strrchr(INS[(at + i) % INS_].file, '.'), end)) { p[0] = (uint8_t)((at + i) % INS_); break; }
    }
    const char *file = INS[p[0] % INS_].file;
    return 1 + (strstr(file, ".csv") || strstr(file, ".gltf") || strstr(file, ".obj") || strstr(file, ".ply") ? text_changed(p + 1, n - 1, most_ - 1, seed / 3) : file_changed(p + 1, n - 1, most_ - 1, seed / 3));
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (!n) return 0;
    work();
    const size_t which = p[0] % INS_;
    Mem m;
    mem_open(&m);
    work_put(INS[which].file, p + 1, n - 1);
    if (INS[which].recipe) work_put("in.star", INS[which].recipe, strlen(INS[which].recipe));
    JsonWrong w;
    const char *ask = jot_fmt(&m, "{%s,\"root\":\"%s\"}", INS[which].ask, work_root);
    const Tree *q = jot_read(&m, (Text){ask, strlen(ask)}, &w);
    if (!q) give_up(w.why);
    work_ask(&m, q);
    unlink(jot_fmt(&m, "%s/%s", work_root, INS[which].file));
    unlink(jot_fmt(&m, "%s/in.star", work_root));
    work_gone(jot_fmt(&m, "%s/out", work_root));
    mem_close(&m);
    return 0;
}
