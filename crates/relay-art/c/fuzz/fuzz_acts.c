// What a recipe has a figure do, done: walks, reaches, falls, fights, faces, by the clip's own calls on a small body with a person's bones, a wolf's, or one of
// eight legs that no template knows. fuzz_recipe.c reads such calls and makes nothing, and a person made whole takes a minute under the checkers: here is one of
// sticks, whose clips are made in some hundredths of a second. [what of][the calls, after `c.`]: the low two bits which body, 4 a clip that has a length already,
// 8 one with things in it, 16 that goes round, 32 finished with a skin that is painted, 64 a weapon in its hands, 128 whole lines and not a call.
#define OWN_CHANGES
#include "fuzz/fuzz_recipe.h"
#include "fuzz/fuzz_bodies.h"
#include "tree/tree.h"
static const char *const SAID[] = {"\"head\"", "\"hand_l\"", "\"hand_r\"", "\"foot_l\"", "\"pelvis\"", "\"spine_01\"", "\"thigh_l\"", "\"root\"", "\"body\"", "\"leg_1_01_l\"", "\"leg_2\"", "\"tail\"", "\"Idle\"", "\"altar\"", "\"cup\"", "\"x\"", "\"left\"", "\"back\"", "\"up\"", "\"in\"",
    "\"walk\"", "\"slash\"", "\"kneel\"", "\"sit\"", "\"lie\"", "\"wave\"", "\"cliff\"", "\"ladder\"", "\"head+0,-.2,0\"", "\"hand_r^0,0,.1\"", "\"rest\"", "\"turn left 20\"", "\"curl up 60, twist 9\"", "\"move down .1\"", "\"trot\"", "\"both\"", "\"hop\"", "\"old\"", "\"angry\""};
size_t LLVMFuzzerCustomMutator(uint8_t *p, size_t n, size_t most_, unsigned seed) {
    if (n < 2) { static const char ONE[] = "\4key(0, \"root\", (0, 0, 9))"; const size_t k = sizeof ONE - 1; if (most_ < k) return n; memcpy(p, ONE, k); return k; }
    if (seed % 13 == 0) { p[0] = (uint8_t)(seed / 13 & 127); if (p[0] & 64) p[0] |= 3; return n; }
    return 1 + text_said(p + 1, n - 1, most_ - 1, seed / 13, SAID, sizeof SAID / sizeof *SAID);
}
/// What one is told after what another is: the second call finds what the first made of the clip.
size_t LLVMFuzzerCustomCrossOver(const uint8_t *a, size_t n, const uint8_t *b, size_t k, uint8_t *out, size_t most_, unsigned seed);
size_t LLVMFuzzerCustomCrossOver(const uint8_t *a, size_t n, const uint8_t *b, size_t k, uint8_t *out, size_t most_, unsigned seed) {
    if (n < 2 || k < 2 || n + k + 2 > most_) return 0;
    memcpy(out, a, n);
    memcpy(out + n, "\nc.", 3);
    memcpy(out + n + 3, b + 1, k - 1);
    if (seed % 2) out[0] |= 4;
    return n + k + 2;
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    if (!n) return 0;
    MakeTool *t = tool();
    Mem m;
    mem_open(&m);
    Bytes b = {0};
    const char *body = BODIES[p[0] % BODIES_];
    bytes_put(&m, &b, body, strlen(body));
    const unsigned how = p[0];
    // Who lies down is laid on the ground at every picture of it: 2.6 s each time by the program itself, thirty times that under the checkers and the look at comparisons.
    bool slow = false;
    static const char *const LIES[] = {"belly", "lie", "sleep", "crawl"};
    for (size_t i = 0; i < sizeof LIES / sizeof *LIES; i++) slow = slow || memmem(p + 1, n - 1, LIES[i], strlen(LIES[i]));
    // A clip before it, for what begins or ends as another does.
    static const char *const HOLDS[] = {"axe(\"bearded\"))", "sword(\"longsword\"), both=True)", "gun(\"rifle\"))", "bow(\"horse\", arrow=\"bodkin\"), hand=\"left\")", "dagger(\"rondel\"), hand=\"left\")", "crossbow(\"hand\"))"};
    const char *with = jot_fmt(&m, "%si = f.clip(\"Idle\", 1, fps=6)\ni.key(0, \"root\", at=(0, 0, 0))\nc = f.clip(\"Own\"%s, fps=%s%s)\n%s", how & 64 ? jot_fmt(&m, "forge.hold(f, forge.%s\n", HOLDS[n % (sizeof HOLDS / sizeof *HOLDS)]) : "", how & 4 ? ", 1" : "", slow ? "4" : "12", how & 16 ? ", loop=True" : "",
        how & 8 ? "s = solid.box((.4, .4, .3), at=(0, -.6, .15))\nc.scene({\"altar\": s, \"cup\": solid.ball(.04, at=(.1, -.5, 1))}, floor=0)\n" : "");
    bytes_put(&m, &b, with, strlen(with));
    if (how < 128) bytes_put(&m, &b, "c.", 2);
    bytes_put(&m, &b, p + 1, n - 1);
    const char *last = how & 32 ? "\nf.texture({\"Skin\": tex.like(\"skin\")}, size=64)\nf.done()\n" : "\nf.done()\n";
    bytes_put(&m, &b, last, strlen(last));
    MakeFiles out;
    MakeNotes notes;
    MakeWrong wrong;
    if (make_recipe(t, &m, &(MakeAsk){.file = "acts.star", .text = (const char *)b.p, .n = b.n}, &out, &notes, &wrong)) for (size_t i = 0; i < out.n; i++) LOOK(out.p[i].b);
    else if (!wrong.message || !*wrong.message) give_up("refused without a reason");
    mem_close(&m);
    return 0;
}
