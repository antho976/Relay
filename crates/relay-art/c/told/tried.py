#!/usr/bin/env python3
"""tried.py <program> [topic ..]: every example of the guide (told/*.txt, between ```) that is a recipe is built by that program, in a folder of its own that is left
in TO (else a new one of the system's) with some 8 GB of cache: take it away after. What does not build is told, and it ends 1. AT=<n> at once (2). An example that begins in the middle of a recipe gets the lines
before it from BEFORE; what is no recipe, or needs a photo or a file nobody has, is in NONE with why. Minutes: names.sh does not run it."""
import json, os, re, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
HERE = os.path.dirname(os.path.realpath(__file__))
CRAB = """f = Figure("SK_Crab")
f.bone("root"); f.bone("body", "root", at=(0, 0, .5)); f.bone("tail_01", "body", at=(0, .3, .5)); f.bone("tail_02", "tail_01", at=(0, .6, .5))
f.add(solid.box((.4, .6, .1), at=(0, 0, .5)), "Shell", bone="body"); f.add(solid.tube([(0, .3, .5), (0, .6, .5)], .02), "Shell", bone="tail_01"); f.add(solid.tube([(0, .6, .5), (0, .9, .5)], .02), "Shell", bone="tail_02")
for n, y in [(1, -.2), (2, .2)]:
    for s, k in [("_l", 1), ("_r", -1)]:
        leg = "leg_%d_0" % n
        f.bone(leg + "1" + s, "body", at=(.2 * k, y, .5)); f.bone(leg + "2" + s, leg + "1" + s, at=(.4 * k, y, .6)); f.bone(leg + "3" + s, leg + "2" + s, at=(.6 * k, y, 0))
        f.add(solid.tube([(.2 * k, y, .5), (.4 * k, y, .6)], .02), "Shell", bone=leg + "1" + s); f.add(solid.tube([(.4 * k, y, .6), (.6 * k, y, 0)], .02), "Shell", bone=leg + "2" + s)
f.done()
"""
BEFORE = {"open": 'f = Figure("SK_Wolf")\n', "edit": 'a = Asset("SM_E")\n', "keys": CRAB, "brushes": 'a = Asset("SM_B")\n',
    "stages": 'a = Asset("SM_X")\na.box((1, .1, 1), at=(0, 0, .5), mat="Oak")\n',
    "textures": 'a = Asset("SM_K")\na.box((.05, .01, .4), at=(0, 0, .2), mat="Blade")\na.box((.03, .03, .15), at=(0, 0, -.07), mat="Grip")\n'}
AFTER = {"edit": 'a.add(e, "Oak"); a.done()\n', "brushes": 'a.add(s, "Clay"); a.done()\n',
    "textures2": 'a = Asset("SM_Bell")\na.lathe([(.1, 0), (.06, .12), (0, .14)], "Bell")\na.texture({"Bell": old_bell}, size=256).done()\n'}
NONE = {"python": "Python of one's own", "photo": "calls of art_match, with photos", "rust more": "numpy, not a recipe"}
def examples():
    for name in sorted(os.listdir(HERE)):
        if not name.endswith(".txt") or name in ("ways.txt", "topics.txt", "usage.txt"): continue
        topic = name[:-4]; blocks = open(os.path.join(HERE, name), encoding="utf-8").read().split("```")[1::2]
        for k, b in enumerate(blocks):
            at = topic + (str(k + 1) if k else "")
            if topic in NONE or "import numpy" in b: continue
            yield at, BEFORE.get(at, "") + b.strip("\n") + "\n" + AFTER.get(at, "")
def main():
    program, only = os.path.realpath(sys.argv[1]), sys.argv[2:]
    root = os.environ.get("TO") or tempfile.mkdtemp(prefix="tried-"); os.makedirs(root, exist_ok=True)
    env = dict(os.environ, RELAY_ART_GPU="0", XDG_CACHE_HOME=root + "/cache", RELAY_ART_SOCKET=root + "/s")
    def one(e):
        at, text = e
        open(f"{root}/{at}.star", "w").write(text)
        r = subprocess.run([program, "build", at + ".star", "--root", root, "--local"], capture_output=True, text=True, env=env)
        try: a = json.loads(r.stdout.strip().split("\n")[-1])
        except ValueError: a = {"ok": False, "error": (r.stdout + r.stderr)[-400:]}
        return at, "" if a.get("ok") and not a.get("failed") else json.dumps(a.get("error") or a.get("fails") or a)[:600]
    todo = [e for e in examples() if not only or re.sub(r"\d+$", "", e[0]) in only]; bad = 0
    with ThreadPoolExecutor(int(os.environ.get("AT", 2))) as pool:
        for at, why in pool.map(one, todo):
            if why: bad += 1
            print(f"{at}: {why or 'built'}", flush=True)
    print(f"{len(todo)} examples, {bad} do not build"); return bad > 0
if __name__ == "__main__": sys.exit(main())
