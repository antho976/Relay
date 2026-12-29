// What the calls left in a worktree and read again at the next: its briefs, snapshots, matches, manifests, the tab's state, art.toml, and models.
// The first byte says which file it is and which call comes upon it; the rest is what lies there.
#include "fuzz/fuzz_text.h"
#include "fuzz/fuzz_work.h"
static const struct { const char *file, *ask; } LEFT[] = {
    {"art.brief.json", "{\"op\":\"brief\",\"path\":\"crate.star\"}"},
    {"art.brief.json", "{\"op\":\"brief\",\"path\":\"crate.star\",\"asset\":\"SM_Pole\",\"met\":{\"1\":{\"part\":\"Steel\"}}}"},
    {"art.brief.json", "{\"op\":\"brief\",\"path\":\"crate.star\",\"asset\":\"SM_Pole\",\"drop\":{\"1\":\"the round top was cut from the design by the owner\"}}"},
    {"art.brief.json", "{\"op\":\"brief\",\"path\":\"crate.star\",\"asset\":\"SM_Pole\",\"set\":{\"must\":[\"a round top\"],\"tris\":400}}"},
    {"art.brief.json", "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"out\"}"},
    {".relay-art/snap/crate/snaps.json", "{\"op\":\"snap\",\"path\":\"crate.star\",\"label\":\"one\"}"},
    {".relay-art/snap/crate/snaps.json", "{\"op\":\"diff\",\"a\":\"crate.star\",\"b\":\"snap\"}"},
    {".relay-art/snap/crate/snaps.json", "{\"op\":\"snap\",\"path\":\"crate.star\",\"against\":\"1\"}"},
    {".relay-art/match/SM_Pole.json", "{\"op\":\"match\",\"path\":\"crate.star\",\"asset\":\"SM_Pole\",\"reference\":\"ref.png\"}"},
    {".relay-art/match/SM_Pole.json", "{\"op\":\"match\",\"path\":\"crate.star\",\"asset\":\"SM_Pole\",\"reference\":\"ref.png\",\"against\":1}"},
    {".relay-art/viewport/state.json", "{\"op\":\"show\",\"path\":\"crate.star\",\"title\":\"A crate\",\"pins\":[{\"at\":[0,0,1],\"text\":\"x\"}]}"},
    {".relay-art/viewport/state.json", "{\"op\":\"show\",\"path\":\"crate.star\",\"beside\":true}"},
    {"out/manifest.json", "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"out\"}"},
    {"game/manifest.json", "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"game\",\"engine\":\"godot\"}"},
    {".relay-art/accepted.json", "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"out\",\"accept\":[{\"check\":\"poke\",\"why\":\"the pole stands in the crate as it was drawn\"}]}"},
    {"art.toml", "{\"op\":\"check\",\"path\":\"crate.glb\"}"},
    {".relay-art/renders/SM_Pole.last.json", "{\"op\":\"render\",\"path\":\"crate.star\",\"of\":[\"SM_Pole\"],\"size\":16,\"samples\":1}"},
    {"some.glb", "{\"op\":\"show\",\"path\":\"some.glb\"}"},
    {"some.glb", "{\"op\":\"check\",\"path\":\"some.glb\"}"},
    {"some.glb", "{\"op\":\"rig\",\"path\":\"some.glb\"}"},
    {"some.glb", "{\"op\":\"render\",\"path\":\"some.glb\",\"of\":\"some.glb\",\"size\":16,\"samples\":1}"},
    {"some.glb", "{\"op\":\"convert\",\"path\":\"some.glb\",\"out\":\"other.glb\"}"},
    {".relay-art/cameras.json", "{\"op\":\"match\",\"path\":\"crate.star\",\"asset\":\"SM_Pole\",\"reference\":\"ref.png\",\"camera\":\"ref\"}"},
    {".relay-art/cameras.json", "{\"op\":\"render\",\"path\":\"crate.star\",\"of\":[\"SM_Pole\"],\"size\":16,\"samples\":1,\"camera\":\"photo:ref\"}"},
    {"some.glb", "{\"op\":\"view\",\"path\":\"some.glb\",\"overlay\":\"all\",\"size\":24}"},
    {"some.glb", "{\"op\":\"match\",\"path\":\"some.glb\",\"reference\":\"ref.png\"}"},
    {"art.photos.json", "{\"op\":\"build\",\"recipe\":\"photo.star\"}"},
    {"art.photos.json", "{\"op\":\"match\",\"reference\":\"ref.png\",\"points\":{\"foot\":{\"ref\":[16,30],\"z\":0},\"rim_l\":[18,2],\"rim_r\":[14,2],\"top\":{\"ref\":[16,2],\"x\":0}},\"size\":{\"height\":0.3}}"},
    {"art.photos.json", "{\"op\":\"build\",\"recipe\":\"fits.star\"}"},
};
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (!n) return 0;
    work();
    const size_t which = p[0] % (sizeof LEFT / sizeof *LEFT);
    Mem m;
    JsonWrong w;
    mem_open(&m);
    work_put(LEFT[which].file, p + 1, n - 1);
    Tree *q = jot_read(&m, (Text){LEFT[which].ask, strlen(LEFT[which].ask)}, &w);
    if (!q) give_up("an ask of this file's that is no JSON");
    jot_set(&m, q, "root", jot_say(&m, "%s", work_root));
    work_ask(&m, q);
    // The next one finds what a worktree has that never had such a file.
    unlink(jot_fmt(&m, "%s/%s", work_root, LEFT[which].file));
    mem_close(&m);
    return 0;
}
