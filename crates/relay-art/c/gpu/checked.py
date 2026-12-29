"""Pictures by the graphics card's part with Vulkan's own checker on, on a machine without such a card: Mesa's lavapipe, a driver that is all processor, follows
rays too. Each ask of service/beside.py's `card_asks` is drawn twice, by the card's programs and by the processor, and the two are held against each other.

    python3 -I c/gpu/checked.py <program> [text of the asks wanted, a|b] [folder to leave the pictures in]

It wants the packages mesa-vulkan-drivers and vulkan-validationlayers (Ubuntu's names), numpy and Pillow. AT_ONCE=<n> asks at a time, 2 if not said. The first picture
of each kind takes its programs' making, 10 to 60 s; Mesa keeps them in ~/.cache. Not clean: whatever the checker said, a card that was not used, pictures
that are further apart than two ways to the same light may be. (Where the lamp's glass stands on its board two faces lie in one place, and which of them a ray meets first is
the driver's choice: those few pixels differ by more.)"""
import ast, collections, concurrent.futures, json, os, re, subprocess, sys, tempfile, time
import numpy as np
from PIL import Image
HERE = os.path.dirname(os.path.realpath(__file__))
PROGRAM = os.path.realpath(sys.argv[1])
ONLY = sys.argv[2] if len(sys.argv) > 2 else ""
KEEP = os.path.realpath(sys.argv[3]) if len(sys.argv) > 3 else None

def beside():
    """What beside.py draws, without running it."""
    out, want = {}, {"THINGS", "LIGHTS", "KINDS", "SMOKES", "card_asks"}
    for n in ast.parse(open(HERE + "/../service/beside.py").read()).body:
        named = {n.name} if isinstance(n, ast.FunctionDef) else {x.id for t in n.targets for x in ast.walk(t) if isinstance(x, ast.Name)} if isinstance(n, ast.Assign) else set()
        if named & want: exec(compile(ast.Module([n], []), "beside.py", "exec"), out)
    return out
B = beside()
# Hair by the strand, near and as it moves, and what grows, flows and lies on land, thousands of times over: beside.py has those from its bigger recipes.
RUNNER = """f = Figure("SK_Runner")
f.human(masc=.4)
f.hair("bob", "ginger")
f.clip("Run", loop=True).walk(3)
f.done()
"""
HEAD = {"camera": {"on": "head", "near": .16}, "size": [96, 96]}
MORE = [("runner.star", {"of": "SK_Runner", **HEAD}), ("runner.star", {"of": {"of": "SK_Runner", "clip": "Run", "time": .2}, "shutter": 1, "light": "hero", **HEAD}),
    ("runner.star", {"of": "SK_Runner", **HEAD, "haze": .3, "motes": "dust", "sky": "fair"}), ("brook.star", {"name": "brook", "size": [128, 72], "draft": True, "camera": {"from": [0, -115, 34], "to": [0, 0, 8]}})]
ASKS = [a for a in B["card_asks"]() if a[1].get("gpu") is not False] + MORE

def drawn(card, top, path, ask):
    os.makedirs(top, exist_ok=True)
    for name, words in (("things.star", B["THINGS"]), ("runner.star", RUNNER), ("brook.star", open(HERE + "/../../recipes/brook.star").read())): open(f"{top}/{name}", "w").write(words)
    env = {**os.environ, "RELAY_ART_GPU": "any" if card else "0", "RELAY_ART_GPU_CHECK": "1", "XDG_RUNTIME_DIR": top, "RELAY_ART_FULL": "1"}
    r = subprocess.run([PROGRAM, "--local", "--root", top, "render", path, json.dumps({"size": [160, 96], "samples": 8, "seconds": 600, "fresh": True, **ask})], env=env, capture_output=True, text=True, cwd=top)
    try: said = json.loads(r.stdout)
    except ValueError: said = {"ok": False, "error": f"end {r.returncode}: {r.stdout[-300:]} {r.stderr[-300:]}"}
    files = []
    def walk(x):
        for y in x.values() if isinstance(x, dict) else x if isinstance(x, list) else []: walk(y)
        if isinstance(x, str) and "\n" not in x and len(x) < 300 and x.endswith(".png") and os.path.isfile(f"{top}/{x}"): files.append(x)
    walk(said)
    # Of a film its strip, which is what else a picture has besides itself.
    files = [f for f in files if "/views/" not in f] or files
    return said, sorted(set(files)), re.findall(r"^Vulkan's checker: (.*)$", r.stderr, re.M), re.findall(r'"drawn_by": ?"([^"]*)"', r.stdout)

def off(a, b):
    """How far the means of two pictures are apart, their pixels, and their worst patch of 8 x 8, as shares of all that is seen."""
    x, y = (np.asarray(Image.open(p)).astype(float) for p in (a, b))
    if x.shape != y.shape: return 9., 9., 9.
    if x.ndim == 2: x, y = x[..., None], y[..., None]
    if x.shape[2] == 4: x, y = (np.concatenate([p[..., :3] * p[..., 3:] / 255, p[..., 3:]], 2) for p in (x, y))
    top = 65535. if x.max() > 255 else 255.
    d = (x - y) / top
    h, w = (n // 8 * 8 for n in d.shape[:2])
    patch = np.abs(d[:h, :w].reshape(h // 8, 8, w // 8, 8, -1).mean((1, 3))).max() if h and w else 0.
    return abs(d.mean()), np.abs(d).mean(), patch

def one(i, path, ask):
    with tempfile.TemporaryDirectory() as t:
        t = f"{KEEP}/{i:03}" if KEEP else t + "/x"
        begun = time.time()
        said, files, words, by = drawn(True, t + "/card", path, ask)
        took = time.time() - begun
        plain, others, _, _ = drawn(False, t + "/processor", path, ask)
        far = [off(f"{t}/card/{f}", f"{t}/processor/{f}") for f in files if f in others] if files == others else [(9., 9., 9.)]
        worst = tuple(max(f[k] for f in far) for k in range(3)) if far else (9., 9., 9.)
        return i, path, ask, said, words, by, worst, [float(x.get("metered") or 0) for x in (said, plain)], took

bad, kinds, n, well = 0, collections.Counter(), 0, 0
asks = [(i, p, a) for i, (p, a) in enumerate(ASKS) if any(o in json.dumps(a) for o in ONLY.split("|"))]
with concurrent.futures.ThreadPoolExecutor(int(os.environ.get("AT_ONCE", 2))) as pool:
    for f in concurrent.futures.as_completed([pool.submit(one, *a) for a in asks]):
        i, path, ask, said, words, by, (mean, each, patch), meter, took = f.result()
        n += 1
        what = []
        if not said.get("ok"): what.append("not drawn: " + str(said.get("error"))[:300])
        elif not by or any(not b.startswith("graphics card") for b in by): what.append(f"drawn by {sorted(set(by))}")
        if words: what.append(f"the checker spoke {len(words)} times: {words[0][:400]}")
        # How wide the eye opens under a sky goes by eighths of a stop, from a glance each of the two takes by itself: a step apart is 1 to 3 % of the light.
        step = abs(meter[0] - meter[1])
        if said.get("ok") and (step > .13 or mean > (.03 if step else .004) or each > (.04 if step else .02) or patch > .12): what.append("the pictures are apart")
        for w in words: kinds[(re.findall(r"\[ ([^\]]*) \]", w) or [w[:60]])[0]] += 1
        well += not what
        print(f"{'ok ' if not what else 'BAD'} {i:3} {took:4.0f} s  mean {mean:.4f} pixel {each:.4f} patch {patch:.3f}{f" (metered {meter[0]} and {meter[1]})" if step else ""}  {json.dumps(ask)[:150]}" + "".join("\n      " + w for w in what), flush=True)
for k, c in kinds.most_common(): print(f"{c:5} times {k}")
print(f"{well} of {n} asks drawn with nothing for Vulkan's checker to say, and as the processor draws them")
sys.exit(well != n)
