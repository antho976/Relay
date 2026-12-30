// Small bodies of sticks, made in some hundredths of a second, for the targets that ask things of a figure (fuzz_acts.c, fuzz_mine.c): each the head of a recipe, `f` its figure.
#pragma once
#define STICK "def stick(n, a, b, r=.03):\n    f.add(solid.tube([a, b], r=r, seg=4), \"Skin\", bone=n)\n"
static const char *const BODIES[] = {
    // A person's, by the names and places Unreal has them at.
    STICK "f = Figure(\"SK_P\")\nf.skeleton(\"biped\", height=1.7)\nstick(\"pelvis\", (0, 0, .9), (0, 0, 1.0), .1)\nstick(\"spine_03\", (0, 0, 1.1), (0, 0, 1.4), .12)\nstick(\"head\", (0, 0, 1.5), (0, 0, 1.7), .08)\n"
        "for s, x in ((\"_l\", 1), (\"_r\", -1)):\n    stick(\"thigh\" + s, (.1 * x, 0, .9), (.1 * x, 0, .5), .05)\n    stick(\"calf\" + s, (.1 * x, 0, .5), (.1 * x, 0, .1), .04)\n    stick(\"foot\" + s, (.1 * x, .04, .03), (.1 * x, -.14, .03))\n    stick(\"upperarm\" + s, (.2 * x, 0, 1.4), (.45 * x, 0, 1.3))\n    stick(\"lowerarm\" + s, (.45 * x, 0, 1.3), (.65 * x, 0, 1.2))\n    stick(\"hand\" + s, (.65 * x, 0, 1.2), (.75 * x, 0, 1.15))\n",
    STICK "f = Figure(\"SK_W\")\nf.skeleton(\"quadruped\", height=.8, tail=4)\nstick(\"pelvis\", (0, .3, .7), (0, 0, .7), .1)\nstick(\"head\", (0, -.6, .9), (0, -.8, .85), .06)\n",
    STICK "f = Figure(\"SK_O\")\nf.bone(\"root\").bone(\"body\", \"root\", at=(0, 0, .5)).bone(\"back\", \"body\", at=(0, .3, .5)).bone(\"head\", \"body\", at=(0, -.4, .6))\nstick(\"body\", (0, .3, .5), (0, -.3, .5), .08)\nstick(\"head\", (0, -.4, .6), (0, -.55, .6), .06)\n"
        "for i in range(4):\n    for s, x in ((\"_l\", 1), (\"_r\", -1)):\n        n = \"leg_%d\" % (i + 1)\n        y = -.3 + .2 * i\n        f.bone(n + \"_01\" + s, \"body\", at=(.1 * x, y, .5)).bone(n + \"_02\" + s, n + \"_01\" + s, at=(.4 * x, y, .6)).bone(n + \"_03\" + s, n + \"_02\" + s, at=(.6 * x, y, 0))\n        stick(n + \"_01\" + s, (.1 * x, y, .5), (.4 * x, y, .6))\n        stick(n + \"_02\" + s, (.4 * x, y, .6), (.6 * x, y, .02))\n",
// One with fingers, for what is held.
    ("def stick(n, a, b, r=.03):\n    f.add(solid.tube([a, b], r=r, seg=6), \"Skin\", bone=n)\nf = Figure(\"SK_P\")\nf.skeleton(\"biped\", height=1.7, fingers=True)\n"
        "stick(\"pelvis\", (0, 0, .9), (0, 0, 1.0), .1)\nstick(\"spine_03\", (0, 0, 1.1), (0, 0, 1.4), .12)\nstick(\"head\", (0, 0, 1.5), (0, 0, 1.7), .08)\nfor s in (\"_l\", \"_r\"):\n"
        "    for a, b, r in ((\"thigh\", \"calf\", .06), (\"calf\", \"foot\", .05), (\"foot\", \"ball\", .04), (\"upperarm\", \"lowerarm\", .04), (\"lowerarm\", \"hand\", .03), (\"hand\", \"middle_01\", .03)):\n"
        "        stick(a + s, f.at(a + s), f.at(b + s), r)\n    for n in (\"thumb\", \"index\", \"middle\", \"ring\", \"pinky\"):\n        for k in (1, 2, 3):\n            p = f.at(\"%s_0%d%s\" % (n, k, s))\n"
        "            q = f.at(\"%s_0%d%s\" % (n, k + 1, s)) if k < 3 else vec.add(p, vec.sub(p, f.at(\"%s_02%s\" % (n, s))))\n            stick(\"%s_0%d%s\" % (n, k, s), p, q, .008)\n"),
};
enum { BODIES_ = sizeof BODIES / sizeof *BODIES };
