// A recipe's calls. A text without an asset of its own is one expression, put where tests/c_recipe has it: with a few things of each kind there.
#pragma once
#include "fuzz/fuzz_text.h"
#include "make/in.h"
// One thread, so that a find is the same each time; under the checker for races as many as may meet.
#if __has_feature(thread_sanitizer)
enum { THREADS_ = 4 };
#else
enum { THREADS_ = 1 };
#endif
static MakeTool *tool(void) { static MakeTool *t; if (!t) t = make_open(&(MakeSet){.threads = THREADS_}); return t; }
static const char BEFORE[] = "def keep(v):\n    k = type(v)\n    if k == \"solid\": a.add(v, \"Kept\")\n    elif k == \"field\": a.add(s.push(v, fine=.2), \"Kept\")\n    elif k in (\"kit\", \"piece\"): a.add(v)\n    print(v)\na = Asset(\"SM_A\")\ns = solid.box((1, 1, 1))\na.add(s, \"First\")\nrng = Rng(\"x\")\nm = physics.sim(\"AN_M\")\n"
    "f = Figure(\"SK_F\")\ng = Figure(\"SK_G\").bone(\"pelvis\", at=(0, 0, 1)).bone(\"head\", \"pelvis\", at=(0, 0, 1.2)).bone(\"hand_l\", \"pelvis\").bone(\"foot_l\", \"pelvis\").plate(\"backplate\", \"Bronze\")\nw = Figure(\"SK_W\").gun(\"revolver\").armor([\"vambrace\", \"gauntlet\"], \"Steel\")\nkeep(";
/// The bodies an expression speaks of, as call/test.c has them: made only for what names one, since a person takes time.
static const char *body_of(const uint8_t *p, size_t n) {
    uint8_t c = n > 1 && p[1] == '.' ? p[0] : 0;
    bool h = c == 'h';
    for (size_t i = 1; i + 1 < n && !h && !c; i++) h = p[i] == 'h' && strchr("=( [", p[i - 1]) && p[i - 1] && strchr(",)].", p[i + 1]) && p[i + 1];
    return c == 'c' ? "h = Figure(\"SK_H\").human()\nc = h.clip(\"Own\")\n" : h ? "h = Figure(\"SK_H\").human()\n" : c == 'b' ? "b = Figure(\"SK_B\").beast(\"wolf\")\n" : c == 'r' ? "r = Figure(\"SK_R\")\n"
        : n > 7 && !memcmp(p, "w.swim(", 7) ? "w = Figure(\"SK_W\").fish(\"trout\", tris=9000).clip(\"Own\", fps=10)\n"
        : c == 'i' ? "i = Figure(\"SK_I\").insect(\"mantis\", tris=4000).clip(\"Own\", fps=10)\n"
        : n > 8 && !memcmp(p, "m.robot(", 8) ? "m = Figure(\"SK_M\").robot(\"drone\", tris=13000, number=\"\").clip(\"Own\", fps=10)\n" : "";
}
__attribute__((unused)) static Text recipe_of(Mem *m, const uint8_t *p, size_t n, const char *after) {
    if (memmem(p, n, "Asset(", 6) || memmem(p, n, ".done(", 6)) return (Text){(const char *)p, n};
    Bytes b = {0};
    const char *body = body_of(p, n);
    bytes_put(m, &b, BEFORE, sizeof BEFORE - 1 - 5);
    bytes_put(m, &b, body, strlen(body));
    bytes_put(m, &b, "keep(", 5);
    bytes_put(m, &b, p, n);
    bytes_put(m, &b, after, strlen(after));
    return (Text){(const char *)b.p, b.n};
}
