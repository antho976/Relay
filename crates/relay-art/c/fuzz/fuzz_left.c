// What the calls left in a worktree and read again at the next: its briefs, snapshots, matches, manifests, the tab's state, art.toml, and models.
// The first byte says which file it is and which call comes upon it; the rest is what lies there.
#define OWN_CHANGES
#include "fuzz/fuzz_file.h"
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
    // New ones go to the end: what was found is known by its number.
    {".relay-art/match/SM_Crate.json", "{\"op\":\"match\",\"path\":\"crate.star\",\"asset\":\"SM_Crate\",\"reference\":\"box.png\"}"},
    {".relay-art/match/SM_Crate.json", "{\"op\":\"match\",\"path\":\"crate.star\",\"asset\":\"SM_Crate\",\"reference\":\"box.png\",\"against\":1}"},
    {".relay-art/match/SM_Crate.json", "{\"op\":\"brief\",\"path\":\"crate.star\",\"asset\":\"SM_Crate\",\"met\":{\"1\":{\"region\":\"middle\"}}}"},
    {".relay-art/match/SM_Crate.json", "{\"op\":\"brief\",\"path\":\"crate.star\"}"},
    {".relay-art/cameras.json", "{\"op\":\"match\",\"path\":\"crate.star\",\"asset\":\"SM_Crate\",\"reference\":\"box.png\"}"},
    {".relay-art/cameras.json", "{\"op\":\"render\",\"path\":\"crate.star\",\"of\":[\"SM_Crate\"],\"size\":16,\"samples\":1,\"camera\":\"photo:box\"}"},
    {".relay-art/viewport/state.json", "{\"op\":\"show\",\"path\":\"crate.star\",\"before\":true}"},
    {"some.glb.origin.json", "{\"op\":\"check\",\"path\":\"some.glb\"}"},
    {"some.glb.origin.json", "{\"op\":\"show\",\"path\":\"some.glb\"}"},
    {"art.toml", "{\"op\":\"build\",\"recipe\":\"crate.star\"}"},
    {"art.toml", "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"out\"}"},
    {"art.photos.json", "{\"op\":\"build\",\"recipe\":\"photo.star\"}"},
    {"art.photos.json", "{\"op\":\"match\",\"reference\":\"ref.png\",\"points\":{\"foot\":{\"ref\":[16,30],\"z\":0},\"rim_l\":[18,2],\"rim_r\":[14,2],\"top\":{\"ref\":[16,2],\"x\":0}},\"size\":{\"height\":0.3}}"},
    {"art.photos.json", "{\"op\":\"build\",\"recipe\":\"fits.star\"}"},
    {".relay-art/snap/crate/snaps.json", "{\"op\":\"snap\",\"path\":\"crate.star\",\"back\":\"one\"}"},
    {".relay-art/snap/crate/snaps.json", "{\"op\":\"snap\",\"path\":\"crate.star\",\"against\":\"one\",\"asset\":\"SM_Crate\",\"photo\":\"box.png\",\"keep\":false}"},
    {".relay-art/snap/crate/snaps.json", "{\"op\":\"build\",\"recipe\":\"crate.star\"}"},
    {"some.glb", "{\"op\":\"snap\",\"path\":\"some.glb\",\"against\":\"crate.glb\"}"},
};
enum { MANY = sizeof LEFT / sizeof *LEFT };
/// Each of the files as the calls themselves leave it: what they are changed from, and what lies beside the one that is changed.
static Bytes real_[MANY], cameras, real_glb;
static void left_ask(Mem *m, const char *ask) {
    JsonWrong w;
    Tree *q = jot_read(m, (Text){ask, strlen(ask)}, &w);
    if (!q) give_up("an ask of this file's that is no JSON");
    jot_set(m, q, "root", jot_say(m, "%s", work_root));
    work_ask(m, q);
}
static void real_ones(void) {
    static const char *const ASKS[] = {"{\"op\":\"render\",\"path\":\"crate.star\",\"of\":[\"SM_Crate\"],\"size\":96,\"samples\":2,\"out\":\"box.png\"}",
        "{\"op\":\"match\",\"path\":\"crate.star\",\"asset\":\"SM_Crate\",\"reference\":\"box.png\"}", "{\"op\":\"match\",\"path\":\"crate.star\",\"asset\":\"SM_Pole\",\"reference\":\"ref.png\"}",
        "{\"op\":\"brief\",\"path\":\"crate.star\",\"asset\":\"SM_Crate\",\"set\":{\"must\":[\"a round top\",\"a foot\"],\"size\":[0.6,0.4,0.04],\"tris\":400,\"reference\":\"box.png\",\"score\":{\"all\":70,\"shape\":60},\"clips\":[\"Walk\"]}}",
        "{\"op\":\"brief\",\"path\":\"crate.star\",\"asset\":\"SM_Crate\",\"met\":{\"1\":{\"region\":\"middle\"}}}",
        "{\"op\":\"snap\",\"path\":\"crate.star\",\"label\":\"one\"}", "{\"op\":\"show\",\"path\":\"crate.star\",\"pins\":[{\"at\":[0,0,1],\"text\":\"x\"}]}", "{\"op\":\"show\",\"path\":\"crate.star\",\"before\":true}",
        "{\"op\":\"render\",\"path\":\"crate.star\",\"of\":[\"SM_Pole\"],\"size\":16,\"samples\":1}"};
    static bool done;
    if (done) return;
    done = true;
    work();
    Mem m;
    mem_open(&m);
    for (size_t i = 0; i < sizeof ASKS / sizeof *ASKS; i++) left_ask(&m, ASKS[i]);
    for (int k = 0; k < 2; k++) {       // the brief is not met, so nothing is exported while it lies there
        for (size_t i = 0; i < MANY; i++) {
            Wrong w;
            const char *at = jot_fmt(&m, "%s/%s", work_root, LEFT[i].file);
            if (!real_[i].n && access(at, F_OK) == 0 && file_load(&work_mem, at, 1 << 24, &real_[i], &w) && !strcmp(LEFT[i].file, ".relay-art/cameras.json")) cameras = real_[i];
            if (k || !strcmp(LEFT[i].file, "art.brief.json")) unlink(at);
        }
        if (!k) { left_ask(&m, "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"out\"}"); left_ask(&m, "{\"op\":\"export\",\"recipe\":\"crate.star\",\"dir\":\"game\",\"engine\":\"godot\"}"); }
    }
    Wrong w;
    if (!file_load(&work_mem, jot_fmt(&m, "%s/crate.glb", work_root), 1 << 24, &real_glb, &w)) give_up(w.why);
    if (!cameras.n) give_up("no camera was kept");
    mem_close(&m);
}
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    if (most_ < 2) return n;
    // Those that look for a camera each time take ten seconds, and what they do else the ones with SM_Crate do too.
#define SLOW(i) ((i) == 8 || (i) == 9 || (i) == 22 || (i) == 25)
    if (!n || seed % 31 == 0) {
        size_t i = seed / 31 % MANY;
        if (SLOW(i)) i = 26;
        real_ones();
        if (real_[i].n && real_[i].n < most_) { p[0] = (uint8_t)i; copy(p + 1, real_[i].p, real_[i].n); return real_[i].n + 1; }
        if (!n) { p[0] = (uint8_t)i; return 1; }
    }
    if (seed % 37 == 1) p[0] = (uint8_t)(seed / 37 % MANY);       // the same upon another call
    if (SLOW(p[0] % MANY) && seed % 64) p[0] = p[0] % MANY == 25 ? 24 : 26 + p[0] % 2;
    const char *file = LEFT[p[0] % MANY].file;
    return 1 + (strlen(file) > 4 && !strcmp(file + strlen(file) - 4, ".glb") ? file_changed(p + 1, n - 1, most_ - 1, seed / 3) : text_changed(p + 1, n - 1, most_ - 1, seed / 3));
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (!n) return 0;
    real_ones();
    const size_t which = p[0] % MANY;
    Mem m;
    mem_open(&m);
    // A camera that was found once is looked for no more, which takes seconds; and one that a call kept is not the next one's.
    work_put(".relay-art/cameras.json", cameras.p, cameras.n);
    if (strstr(LEFT[which].ask, "\"region\"") || (which == 29 && real_[0].n)) work_put("art.brief.json", real_[0].p, real_[0].n);
    if (strstr(LEFT[which].file, "origin")) work_put("some.glb", real_glb.p, real_glb.n);
    work_put(LEFT[which].file, p + 1, n - 1);
    left_ask(&m, LEFT[which].ask);
    // The next one finds what a worktree has that never had such a file.
    unlink(jot_fmt(&m, "%s/%s", work_root, LEFT[which].file));
    unlink(jot_fmt(&m, "%s/art.brief.json", work_root));
    unlink(jot_fmt(&m, "%s/some.glb", work_root));
    mem_close(&m);
    return 0;
}
