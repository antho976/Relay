// A picture asked for, drawn: what fuzz_ask.c only reads. Lights, skies, smoke, effects, sheets, films, cut-outs and grades over a folder with a glass cup, a
// thing of leaves, one that glows and a small figure with clips and strands, at the size of a stamp. One line of JSON, as `render` takes it.
#include "fuzz/fuzz_tame.h"
static const char SCENE[] =
    "a = Asset(\"SM_Cup\")\na.lathe([(.03, 0), (.04, .1), (.038, .1), (.028, .004), (0, .004), (0, 0)], \"Glass\")\na.box((.02, .02, .02), (0, 0, .02), \"Wood\")\na.done()\n"
    "b = Asset(\"SM_A\")\nb.box((.3, .3, .3), (0, 0, .15), \"Oak\")\nb.sheet([(0, 0), (.3, 0), (.15, .3)], holes=[], t=.001, mat=\"Leaf\")\nb.done()\n"
    "d = Asset(\"SM_B\")\nd.box((.1, .1, .2), (0, 0, .1), \"Ember\")\nd.add(solid.ball(.05, at=(0, 0, .3)), \"Ice\")\nd.done()\nmaterial(\"Ember\", glow=\"#ff6a1a\", power=4)\nmaterial(\"Ice\", glass=1, ior=1.3, depth=.1)\n"
    "e = Asset(\"SM_C\")\ne.lathe([(0, 0), (.1, 0), (.1, .1), (0, .1)], \"Steel\")\ne.done()\n"
    "f = Figure(\"SK_Man\")\nf.bone(\"root\").bone(\"pelvis\", \"root\", at=(0, 0, .9)).bone(\"spine_01\", \"pelvis\", at=(0, 0, 1.1)).bone(\"head\", \"spine_01\", at=(0, 0, 1.5)).bone(\"hand_r\", \"spine_01\", at=(-.5, 0, 1.2))\n"
    "f.add(solid.box((.4, .2, .7), at=(0, 0, 1.1)), \"Coat\", bone=\"pelvis\")\nf.add(solid.ball(.12, at=(0, 0, 1.6)), \"Skin\", bone=\"head\")\nf.add(solid.box((.3, .06, .06), at=(-.4, 0, 1.2)), \"Belt\", bone=\"hand_r\")\n"
    "for n in (\"Walk\", \"Idle\"):\n    c = f.clip(n, 1, fps=10)\n    c.key(0, \"spine_01\", (0, 0, 0))\n    c.key(1, \"spine_01\", (20, 0, 9))\nf.done()\nput(\"SM_A\", (1, 0, 0))\nput(\"SM_B\", (0, 1, 0), 30)\nput(\"SM_Cup\", (0, 0, 0))\neffect(\"Orb\", \"orb\", at=\"hand_r\")\n";
/// Names that are none here become ones that are: an ask of nothing is only refused.
static void known(Mem *m, Tree *t, int deep) {
    static const char *const OF[] = {"SM_Cup", "SM_A", "SM_B", "SM_C", "SK_Man"};
    if (deep > 9) return;
    if (t->kind == JSON_LIST) { for (size_t i = 0; i < t->n; i++) if (t->p[i].is->kind == JSON_OBJECT) known(m, t->p[i].is, deep + 1); }
    if (t->kind != JSON_OBJECT) return;
    Tree *of = jot_there(t, "of");
    if (of && of->kind == JSON_TEXT) {
        bool is = false;
        for (size_t i = 0; i < sizeof OF / sizeof *OF; i++) is |= jot_is(of, OF[i]);
        if (!is) jot_set(m, t, "of", jot_say(m, "%s", OF[of->text.n % 5]));
    } else if (of) known(m, of, deep + 1);
}
int LLVMFuzzerTestOneInput(const uint8_t *p, size_t n) {
    static bool there;
    work();
    if (!there) { work_put("scene.star", SCENE, sizeof SCENE - 1); there = true; }
    Mem m;
    JsonWrong w;
    mem_open(&m);
    Tree *q = jot_read(&m, (Text){(const char *)p, n}, &w);
    if (q && q->kind == JSON_OBJECT && tame(q, 0)) {
        smaller(&m, q);
        known(&m, q, 0);
        Tree *of = jot_there(q, "of");
        if (!of) jot_set(&m, q, "of", jot_say(&m, "SM_Cup"));
        jot_set(&m, q, "op", jot_say(&m, "render"));
        jot_set(&m, q, "path", jot_say(&m, "scene.star"));
        jot_set(&m, q, "size", jot_whole(&m, 24));
        jot_set(&m, q, "samples", jot_whole(&m, 1));
        // Air that is lit is made for the whole room, whatever the picture's size: a rough one takes a tenth of the time. Smoke is grown first, for half a minute.
        static const char *const AIRY[] = {"mood", "haze", "fog", "rays", "motes", "sky", "effects", "smoke"};
        bool airy = n % 4 != 3;
        for (size_t i = 0; i < sizeof AIRY / sizeof *AIRY; i++) airy |= jot_there(q, AIRY[i]) != NULL;
        if (airy) jot_set(&m, q, "draft", jot_bool(&m, true));
        if ((memmem(p, n, "\"smoke\"", 7) || memmem(p, n, "explosion", 9)) && n % 128) { mem_close(&m); return 0; }
        static const char *const LONG[] = {"seconds", "depth", "exact", "noise"};
        for (size_t i = 0; i < sizeof LONG / sizeof *LONG; i++) if (jot_there(q, LONG[i])) jot_set(&m, q, LONG[i], jot_whole(&m, 1));
        jot_set(&m, q, "root", jot_say(&m, "%s", work_root));
        work_ask(&m, q);
    }
    mem_close(&m);
    return 0;
}
