// A recipe's calls. A text without an asset of its own is one expression, put where tests/c_recipe has it: with a few things of each kind there.
#pragma once
#include "fuzz/fuzz_text.h"
#include "make/in.h"
static MakeTool *tool(void) { static MakeTool *t; if (!t) t = make_open(&(MakeSet){.threads = 1}); return t; }
static const char BEFORE[] = "def keep(v):\n    k = type(v)\n    if k == \"solid\": a.add(v, \"Kept\")\n    elif k == \"field\": a.add(s.push(v, fine=.2), \"Kept\")\n    elif k in (\"kit\", \"piece\"): a.add(v)\n    print(v)\na = Asset(\"SM_A\")\ns = solid.box((1, 1, 1))\na.add(s, \"First\")\nrng = Rng(\"x\")\nm = physics.sim(\"AN_M\")\n"
    "f = Figure(\"SK_F\")\ng = Figure(\"SK_G\").bone(\"pelvis\", at=(0, 0, 1)).bone(\"head\", \"pelvis\", at=(0, 0, 1.2)).bone(\"hand_l\", \"pelvis\").bone(\"foot_l\", \"pelvis\").plate(\"backplate\", \"Bronze\")\nw = Figure(\"SK_W\").gun(\"revolver\").armor([\"vambrace\", \"gauntlet\"], \"Steel\")\nkeep(";
static Text recipe_of(Mem *m, const uint8_t *p, size_t n, const char *after) {
    if (memmem(p, n, "Asset(", 6)) return (Text){(const char *)p, n};
    Bytes b = {0};
    bytes_put(m, &b, BEFORE, sizeof BEFORE - 1);
    bytes_put(m, &b, p, n);
    bytes_put(m, &b, after, strlen(after));
    return (Text){(const char *)b.p, b.n};
}
