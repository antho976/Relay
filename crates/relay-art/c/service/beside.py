# beside.py <the Rust's program> <the C's> <relay-art's folder> [words|drawn|haired|judged|seen|moved|films|bodies|recipes|lines|mcp|ends|stop|falls ..]: beside.sh says what this is.
# moved: rig, film and convert of files (20 minutes). bodies: of moves.star's own figures (an hour; FIGURES=a,b for some), only when asked for by name.
# weighed: figures' files under review, match and query (10 minutes); weighed_bodies, weighed_real: recipes' figures; reached: what was refused last.
# Every program that is
# started here gets a home, a cache and a socket in a folder made with mkdtemp, and is ended by its own number.
import base64, hashlib, json, os, random, re, shutil, signal, socket, stat, struct, subprocess, sys, tempfile, time, zlib

RUST, C, CRATE = sys.argv[1:4]
WHICH = sys.argv[4:] or ["words", "drawn", "haired", "judged", "seen", "films", "moved", "lines", "mcp", "ends", "stop", "falls"]
top = os.path.realpath(tempfile.mkdtemp(prefix="art-beside-"))
CRATE_STAR = '''a = Asset("SM_Crate")
a.box((0.6, 0.4, 0.04), (0, 0, 0.02), "Oak")
a.box((0.1, 0.02, 0.1), (0, -0.21, 0.2), "Gold")
a.done()
'''
FAILS = 'c = Asset("SM_Open")\nc.tube([(0, 0, 0), (0, 0, .2)], .01, "Steel", cap = False)\nc.done()\nd = Asset("Lamp")\nd.lathe([(0, 0), (.02, 0), (.02, .03), (0, .03)], "Steel", inside = True)\nd.done()\n'
# Cloths of an asset: how each fell, and that it still moves.
HANGS = 'a = Asset("SM_Hang")\na.add(cloth.rect(.2, .15, on=[solid.ball(.04, at=(0, 0, .15))], floor=0, time=.3), "Linen")\na.add(cloth.rect(.2, .2, at=(0, 0, 3), floor=0, time=.3).move((1, 0, 0)), "Wool")\na.done()\n'
bad, told = [], []

class Side:
    exact = False
    def __init__(self, name, program):
        self.name, self.program, self.top = name, program, os.path.join(top, name)
        self.root = os.path.join(self.top, "work")
        for d in ("home", "cache", "run", "work/art", "other", "tmp"): os.makedirs(os.path.join(self.top, d))
        for f, t in (("art/crate.star", CRATE_STAR), ("fails.star", FAILS), ("hangs.star", HANGS), ("bad.star", 'a = Asset("SM_X")\na.box((1, 1), (0, 0, 0), "Oak")\n')): open(os.path.join(self.root, f), "w").write(t)
        shutil.copy(os.path.join(CRATE, "tests/whole/crate.glb"), self.root)
        shutil.copytree(os.path.join(self.root, "art"), os.path.join(self.top, "other/art"))
        self.env = {"PATH": "/usr/bin:/bin", "HOME": self.top + "/home", "XDG_CACHE_HOME": self.top + "/cache", "XDG_RUNTIME_DIR": self.top + "/run", "TMPDIR": self.top + "/tmp", "RELAY_ART_THREADS": os.environ.get("THREADS", "2"), "RELAY_ART_FULL": "1", "RELAY_ART_GPU": "0", "USER": "somebody"}
        self.daemons = []
    def run(self, args, root=None, timeout=120, **env):
        env = {k: v.replace("{TOP}", self.top) for k, v in env.items()}
        r = subprocess.run([self.program, *args], cwd=root or self.root, env={**self.env, **env}, stdin=subprocess.DEVNULL, capture_output=True, timeout=timeout)
        return r.returncode, self.plain(r.stdout.decode()), self.plain(r.stderr.decode())
    def plain(self, s):
        s = s.replace(self.top, "{TOP}").replace(os.path.basename(self.program) + "-", "relay-art-")
        # Where a clip's seconds and all other numbers are to be the same, only how long the call took is not.
        if self.exact: s = re.sub(r',\s*"time": ?"\d+ s: [^"]*"', "", s)          # told only of what took long
        if self.exact: return re.sub(r"(?m)^relay-art: \d+ s, [0-9.]+ GB: .*\n", "", re.sub(r'("(?:ms|scene_mb|render_ms)": ?)[-0-9.e+]+', r"\1", s))
        s = re.sub(r'("(?:ms|eval_ms|paint_ms|uptime_s|draw_ms|encode_ms|render_ms|memory_mb|in_use_mb|gb|pid|seconds|things)": ?)[-0-9.e+]+', r"\1", s)
        s = re.sub(r'("(?:parts|assets)": ?\{"entries": ?)\d+(, ?"bytes": ?)\d+(, ?"hits": ?)\d+(, ?"misses": ?)\d+', r"\1\2\3\4", s)
        # How much memory its scene takes is each program's own, and how long it is at a thing the machine's.
        s = re.sub(r'("scene_mb": ?)[0-9.]+', r"\1", s)
        s = re.sub(r"(?m)^relay-art: \d+ s, [0-9.]+ GB: .*\n", "", s)
        s = re.sub(r"(?m)^relay-art: \d+ s: .*\n", "", s)
        s = re.sub(r',\s*"time": ?("[^"]*"|\{[^{}]*\})', "", s)       # told only of what took long
        return re.sub(r"relay-art-[0-9a-f]{8}\.sock", "relay-art-X.sock", s)
    def serve(self, sock="art.sock", *args, **env):
        path = os.path.join(self.top, "run", sock)
        p = subprocess.Popen([self.program, "serve", *args], cwd=self.root, env={**self.env, "RELAY_ART_SOCKET": path, **env}, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
        self.daemons.append(p)
        for _ in range(1000):
            if p.poll() is not None: raise SystemExit(f"{self.name}: the daemon ended: {p.stderr.read()}")
            try: return p, path, Line(path)
            except OSError: time.sleep(.01)
        raise SystemExit("no daemon")
class Line:
    def __init__(self, path): self.s = socket.socket(socket.AF_UNIX); self.s.settimeout(120); self.s.connect(path); self.b = b""
    def put(self, b): self.s.sendall(b)
    def get(self):
        while b"\n" not in self.b:
            k = self.s.recv(65536)
            if not k: r, self.b = self.b, b""; return r.decode() if r else None
            self.b += k
        r, self.b = self.b.split(b"\n", 1)
        return r.decode()
    def ask(self, q): self.put(json.dumps(q).encode() + b"\n"); return self.get()
    def close(self): self.s.close()
sides = [Side("rust", RUST), Side("in_c", C)]
# ANSWERS=write: what the Rust says is written down in c/answers/beside.json, group by group. ANSWERS=hold: both programs are the one in C, and what it says is
# held against that: so it goes on when the Rust is gone. In the order they are told, as the same words may be asked twice.
KEEPS, KEPT_AT, KEPT = os.environ.get("ANSWERS"), os.path.join(CRATE, "c/answers/beside.json"), {}
if KEEPS: KEPT = json.load(open(KEPT_AT)) if os.path.exists(KEPT_AT) else {}
NOW, GROUP = [], [""]
def kept_as(a): a = repr(a); return a if len(a) < 400 else [len(a), hashlib.sha256(a.encode(errors="replace")).hexdigest()[:24], a[:200]]
def alike(what, a, b):
    told.append(what)
    if KEEPS == "write": NOW.append([what[:200], kept_as(a)])
    if KEEPS == "hold":
        w, n = KEPT.get(GROUP[0], []), len(NOW); NOW.append(None)
        if n >= len(w) or w[n][0] != what[:200]: bad.append(f"{what}: was not asked then, or not here: {w[n][0] if n < len(w) else 'nothing more'}"); return
        if kept_as(b) != w[n][1]: bad.append(f"{what}\n    then {str(w[n][1])[:900]}\n    now  {str(kept_as(b))[:900]}")
        return
    if os.environ.get("ALL"): print(what, "\n   ", str(b)[:400])
    if a != b:
        # From a little before where they part.
        x, y = str(a), str(b)
        at = max(0, next((i for i, (p, q) in enumerate(zip(x, y)) if p != q), min(len(x), len(y))) - 200)
        bad.append(f"{what}\n    {x[at:at + 900]}\n  C {y[at:at + 900]}")
LATER, SAID, REFUSED, HEARD = [0], [0], [], []
def both(what, f):
    a, b = f(sides[0]), f(sides[1])
    # Where the Rust itself stops there is nothing to be alike with; the C is to say no in words.
    if '"panic":true' in str(a) and '"ok":false' in str(b): print(f"the Rust stops, the C refuses: {what}"); return a, b
    if '"ok":true' in str(a): SAID[0] += 1; HEARD.append(str(a))
    elif '"ok":false' in str(a): REFUSED.append(what)
    if "not in C yet" in str(b): LATER[0] += 1; print(f"not in C yet: {what}"); return a, b
    alike(what, a, b)
    return a, b

def words():
    local = [
        ["spec"], ["spec", "show"], ["spec", "nothing"], ["spec", "--pretty"], ["build", "art/crate.star"], ["build", "art/crate.star", "SM_Crate", "--pretty"], ["build", "art/crate.star", "SM_Crat"], ["build", "fails.star"], ["check", "hangs.star"], ["build", "bad.star"], ["build", "none.star"],
        ["check", "crate.glb"], ["check", "art/crate.star"], ["query", "art/crate.star", '{"bbox": "SM_Crate"}'], ["query", "art/crate.star", "{bbox"], ["query", "art/crate.star"], ["where", "art/crate.star", "0", ".2", "-1e-2"], ["where", "art/crate.star", "0", "x", "1"], ["where", "art/crate.star", "0", "1"], ["where", "art/crate.star", "inf", "nan", "0x10"],
        ["export", "art/crate.star", "out"], ["export", "art/crate.star", "game", "--godot"], ["export", "fails.star", "out"], ["export", "fails.star", "out", "--force"], ["export", "fails.star", "out", "--accept", '[{"check": "inside_out", "of": "Lamp", "why": "one looks at it from within, as a well"}]'], ["export", "fails.star", "out", "--accept", "[{"], ["export", "art/crate.star", "../out"], ["export", "art/crate.star"],
        ["show", "art/crate.star"], ["show", "art/crate.star", "turn=30", "tilt=.5", "title=A crate", "of=[\"SM_Crate\"]"], ["show", "art/crate.star", '{"turn": 3}'], ["show", "art/crate.star", "turn"], ["show", "art/crate.star", "=3"], ["show", "art/crate.star", "a-b=3"], ["show", "art/crate.star", "turn=+5"], ["show", "art/crate.star", "turn=inf"], ["show", "art/crate.star", "size=1."], ["show"],
        ["diff", "art/crate.star", "fails.star"], ["diff", "art/crate.star", "art/crate.star", "--picture"], ["diff", "a"], ["view", "art/crate.star"], ["grain"], ["nothing"], [], ["--pretty"], ["build"], ["stop", "x=3"], ["stop", "force"], ["stop", "force=true"], ["stop", "--force"], ["stats", "--root", "/nowhere/at/all"], ["build", "art/crate.star", "--root", "../other"], ["build", "--root", "other", "art/crate.star"], ["build", "art/crate.star", "--root"], ["build", "a\nb.star"], ["build", "Größe.star"],
        ["rig", "art/crate.star", "x"], ["film", "crate.glb", "{"], 
    ]
    for w in local: both("--local " + " ".join(w), lambda s: s.run(["--local", *w]))
    both("--local stats", lambda s: s.run(["--local", "stats"]))
    files = lambda s: sorted(files_of(s).items())             # as for every group: without git's own, times and keys
    a, b = files(sides[0]), files(sides[1])
    alike(f"the {len(a)} files of --local", [x[0] for x in a], [x[0] for x in b])
    for x, y in zip(a, b): alike(x[0], x[1], y[1])
    both("write roots", lambda s: s.run(["--local", "build", "art/crate.star"], RELAY_ART_WRITE_ROOTS=s.top + "/other:/nowhere"))
    both("its own write root", lambda s: s.run(["--local", "build", "art/crate.star"], RELAY_ART_WRITE_ROOTS=s.root))
    # And by a daemon the first of them starts.
    both("stop, and there is none", lambda s: s.run(["stop"]))
    for w in local + [["snap", "art/crate.star"], ["review", "art/crate.star"]]:
        # What fell is kept on disk by the C and not by the Rust: the second time only one of them says "cached".
        if not w or w[0] == "stop" or "hangs.star" in w: continue
        both("daemon " + " ".join(w), lambda s: s.run(w))
    both("stats", lambda s: s.run(["stats"]))
    for s in sides:
        socks = [f for f in os.listdir(s.top + "/run") if f.endswith(".sock")]
        alike(f"{s.name}: one socket, its owner's alone", (1, "0o600"), (len(socks), oct(stat.S_IMODE(os.stat(s.top + "/run/" + socks[0]).st_mode))))
    both("stop", lambda s: s.run(["stop"]))
    for s in sides: alike(f"{s.name}: its socket is gone", [], [f for f in os.listdir(s.top + "/run") if f.endswith(".sock")])

THINGS = '''tex.tile("T_Weave", tex.like("cloth", weave="plain"), size=128, metres=.2)
material("Pane", like="glass", color="#88ccee")
effect("Fire", "flame", size=.3)
a = Asset("SM_Jug")
a.lathe([(0, 0), (.06, 0), (.07, .1), (.03, .16), (.03, .2), (0, .2)], "Clay")
a.tube([(.06, 0, .15), (.1, 0, .14), (.1, 0, .06), (.065, 0, .04)], .008, "Clay")
a.texture({"Clay": tex.like("terracotta")}, size=128)
a.done(lods=[.5], shatter=shatter(3))
b = Asset("SM_Lamp")
b.box((.2, .2, .02), (0, 0, .01), "Oak")
b.box((.1, .1, .2), (0, 0, .12), "Pane")
b.lathe([(0, .06), (.02, .08), (0, .12)], "Glow_Heart")
b.done()
c = Asset("SM_Sign")
c.box((.4, .03, .3), (0, 0, .15), "Pine")
c.texture({"Pine": tex.like("wood")}, size=128, out="png")
c.done()
d = Asset("SM_Never")
d.box((1, 1, 1), (0, 0, .5), "Oak")
render("Still", of=["SM_Jug"], size=(96, 72), samples=4)
render("Both", of=["SM_Jug", {"of": "SM_Lamp", "at": [.3, 0, 0]}], size=(96, 72), samples=4, camera=[{"name": "left", "turn": 30}, {"name": "right", "turn": -30}])
'''
def files_of(s):
    out = {}
    for d, ds, fs in os.walk(s.root):
        ds[:] = [x for x in ds if x != ".git"]
        for f in fs:
            p = os.path.join(d, f)
            if "state.json" in f: continue
            b = open(p, "rb").read()
            # What a build is called by, and a picture's key, are each program's own; what is made is not.
            if f.endswith(".json"): b = re.sub(r'("(?:key|build|of_build|drawn_as)": ?)"[0-9a-f]{12,64}"', r'\1K', s.plain(b.decode()))
            # So is what a figure is known by where a match or a brief was kept of it.
            if f.endswith(".json"): b = re.sub(r'("of": ?)"[0-9a-f]{12}"', r'\1K', b)
            k = os.path.relpath(p, s.root)
            out[re.sub(r"[0-9a-f]{32}", hashlib.md5(b).hexdigest(), k) if "/viewport/" in k else k] = b
    return out
def same_files(what):
    a, b = files_of(sides[0]), files_of(sides[1])
    if not LATER[0]: alike(f"{what}: which files", sorted(a), sorted(b))           # what is not in C yet makes no files
    both_ = [k for k in a if k in b]
    if not both_: raise SystemExit(f"{what}: no file was made by both")
    for k in sorted(a):
        if k in b: alike(f"{what}: {k}", a[k], b[k])
    print(f"{what}: {len(both_)} files of both, {sum(len(a[k]) for k in both_) >> 10} KB of them")
def each(all):
    for i, w in enumerate(all): both(" ".join(w), lambda s: s.run((["--local"] if LOCAL else []) + w))
LOCAL = os.environ.get("DAEMON") is None
def things():
    for s in sides:
        for n, t in (("things.star", THINGS), ("empty.star", 'a = Asset("SM_X")\na.box((1, 1, 1), (0, 0, 0), "Oak")\n'), ("text.png", "no picture")): open(f"{s.root}/{n}", "w").write(t)
    def built(s):
        r = s.run(["--local", "build", "things.star"])
        return (r[0], re.sub(r'"cached":(true|false),', "", r[1]), r[2])         # said otherwise of what is on the shelf already (PLAN.md)
    a, _ = both("the things to draw", built)
    if a[2] or '"failed":0' not in a[1]: raise SystemExit(f"the recipe that all is drawn of makes nothing: {a}")
def drawn():
    things()
    t = "things.star"
    each([["view", t, "SM_Jug"], ["view", t, "SM_Jug", "--size", "200", "--views", "front"], ["view", t, "SM_Jug_S01", "--size", "128"], ["view", t, "SM_Jug_S01", "--overlay", "parts", "--size", "128"], ["view", t, "SM_Lamp", "--size", "200"], ["view", t, "SM_Lamp", "--overlay", "uv"], ["view", t, "SM_Lamp", "--overlay", "textured", "--size", "128", "--zoom", "3", "--at", "0,0,.1"],
        *[["view", t, "SM_Jug", "--overlay", o, "--size", "160"] for o in ("materials", "wear", "dirt", "parts", "textured", "clay", "checker", "uv", "maps", "color", "normal", "orm", "ao", "rough", "metal", "height", "edge", "glow", "odd")],
        ["view", t, "SM_Sign", "--size", "160"], ["view", t, "SM_Sign", "--turn", "200", "--tilt", "-10", "--views", "solid"], ["view", t, "SM_Jug", "--views", "back"], ["view", t, "T_Weave", "--size", "160"], ["view", t, "T_Weave", "--size", "160", "--turn", "20"], ["view", t, "T_Weave", "--overlay", "normal", "--size", "160"], ["view", t, "Fire", "--size", "128"],
        ["view", t, "SM_Jag"], ["view", t, "SM_Never"], ["view", t], ["view", "none.star", "SM_Jug"], ["view", "bad.star", "SM_X"], ["view", "../x.star", "SM_X"], ["view", "crate.glb", "SM_Crate"], ["view", "empty.star", "SM_X"],
        ["render", t], ["render", t, "name=Still"], ["render", t, "name=Still"], ["render", t, "name=Still", "fresh=true"], ["render", t, "name=Both"], ["render", t, "name=Stil"], ["render", t, '{"of": ["SM_Lamp"], "size": 64, "samples": 2, "light": "night"}'], ["render", t, '{"of": ["SM_Jug_S01"], "size": 64, "samples": 2}'], ["render", t, '{"of": ["SM_Sign"], "size": 64, "samples": 2, "out": "pic/sign.png"}'],
        ["render", t, '{"of": ["SM_Jug"], "size": 64, "draft": true, "name": "quick"}'], ["render", t, '{"of": ["SM_Jug"], "size": 64, "samples": 2, "mats": {"Clay": {"tile": "T_Weave"}}, "floor": {"tile": "T_Weave"}}'], ["render", t, '{"of": ["SM_Jag"]}'], ["render", t, '{"of": ["SM_Jug"], "size": 9, "odd": 1}'], ["render", t, '{"of": ["SM_Jug"], "size": 64, "samples": 2, "out": "../x.png"}'], ["render", t, '{"of": ["SM_Jug"], "mats": {"Wood": {"rough": 1}}}'],
        ["render", t, '{"of": ["SM_Jug"], "size": 64, "samples": 2, "mats": {"Clay": {"tile": "T_Weave"}}}'], ["render", t, '{"of": ["SM_Jug"], "size": 48, "samples": 1, "sheet": {"turns": 4}}'],
        ["render", "crate.glb", "size=64", "samples=2"], ["render", "none.star"], ["render", "bad.star"], ["render", "text.png"], ["render"], ["render", t, '{"of": [{"of": "SM_Jug", "turns": 1}], "size": 48, "samples": 1, "sheet": {"frames": 3}}'], ["render", t, '{"effects": ["Fire"], "size": 64, "samples": 2, "of": []}'], ["render", t, '{"of": ["SM_Lamp"], "size": 48, "samples": 1, "video": {"seconds": 0.5}, "camera": {"spin": 90}}'],
        ["film", t, "figure=Fire", "size=64", "frames=3"], ["film", t, "figure=Fire", "size=64", "video=true"], ["film", t], ["film", "none.star"], ["film"],
        ["effect", "smoke", "out=fx/smoke.png", "frames=4", "size=256"], ["effect", "fire", "out=fx/fire.png", "frames=4", "size=256", "seed=3"], ["effect", "blast", "frames=4", "size=256"], ["effect", "smoke", "out=fx/six.png", "frames=4", "size=256", "sixway=true", "vectors=true"], ["effect", "smoke", "out=fx/film.png", "frames=4", "size=256", "video=true"], ["effect", "smok"], ["effect"], ["effect", "smoke", "out=../x.png"], ["effect", "smoke", "frames=x"], ["effect", "smoke", "odd=1"],
        ["grain", "grains"], ["grain", "grains/more//", "--pictures"], ["grain", "../out"], ["grain", ""],
        ["diff", t, "art/crate.star", "--picture"], ["diff", t, "changed.star"]])
    for s in sides: open(s.root + "/changed.star", "w").write(THINGS.replace("(.03, .2), (0, .2)]", "(.04, .24), (0, .24)]").replace("(.1, .1, .2)", "(.1, .1, .25)"))
    each([["diff", t, "changed.star"], ["diff", t, "changed.star", "--picture"], ["diff", "changed.star", t, "--picture"]])
    same_files("drawn")

HAIRED = '''f = Figure("SK_Horse")
f.beast("horse", tris=6000)
f.texture({"Head": tex.like("leather")}, size=256)
f.done()
g = Figure("SK_Wolf")
g.beast("wolf", tris=6000)
g.texture(tex.body(g, coat="grey"), size=256)
g.groom("fur", thick=.1, tris=8000)
g.done()
'''
def haired():
    """Painted beasts by the strand and by its strips: the skin under them is the same in both."""
    for s in sides: open(s.root + "/haired.star", "w").write(HAIRED)
    each([["render", "haired.star", json.dumps({"of": [{"of": n, **c}], "size": 480, "samples": 2, "light": "studio", "name": f"{n}{i}"})] for n in ("SK_Horse", "SK_Wolf") for i, c in enumerate(({}, {"cards": True}))])
    same_files("haired")

def judged():
    things()
    t = "things.star"
    each([["review", t], ["review", t, "asset=SM_Jug"], ["review", t, '{"assets": ["SM_Lamp", "SM_Sign"], "platform": "switch"}'], ["review", t, "platform=toaster"], ["review", t, "platform=mobile"], ["review", "fails.star"], ["review", "fails.star", '{"accept": [{"check": "inside_out", "of": "Lamp", "why": "one looks at it from within, as a well"}]}'], ["review", "fails.star", '{"accept": [{"check": 3}]}'],
        ["review", "empty.star"], ["review", "bad.star"], ["review", "none.star"], ["review"], ["review", t, "asset=SM_Jag"], ["review", t, "asset=SM_Never"], ["review", t, "inline=true", "asset=SM_Lamp"], ["review", "art/crate.star"], ["review", "none.glb"],
        ["query", t, '{"parts": "SM_Lamp"}'], ["query", t, '{"parts": true, "asset": "SM_Lamp"}'], ["query", t, '{"parts": "Oak"}'], ["query", "art/crate.star", '{"parts": "all"}'], ["query", "art/crate.star", '{"parts": "Oak"}'], ["query", t, '{"fit": ["Pane_box", "Oak_box"], "asset": "SM_Lamp"}'], ["query", t, '{"fit": ["Pane", "Oak"], "asset": "SM_Lamp"}'], ["query", t, '{"fit": ["Pane"], "asset": "SM_Lamp"}'], ["query", t, '{"fit": ["Pane", "Pine"], "asset": "SM_Lamp"}'],
        ["query", t, '{"sym": "SM_Jug"}'], ["query", t, '{"see": "Oak", "asset": "SM_Lamp"}'], ["query", t, '{"see": "Oak", "asset": "SM_Lamp", "camera": {"turn": 40}}'], ["query", t, '{"sizes": "SM_Jug"}'], ["query", t, '{"sweep": ["Oak", "Pane"], "asset": "SM_Lamp"}'], ["query", t, '{"sizes": true}'], ["query", t, '{"parts": "SM_Jag"}'], ["query", "empty.star", '{"parts": "all"}'], ["query", t, '{"sym": 3, "asset": "SM_Jug"}'],
        ["render", t, '{"of": ["SM_Jug"], "size": [200, 260], "samples": 6, "light": "product", "background": "#c8c8c8", "camera": {"turn": 25, "tilt": 10, "lens": 60}, "out": "ref.png"}'], ["render", t, '{"of": ["SM_Lamp"], "size": [200, 260], "samples": 6, "background": "#c8c8c8", "out": "other.png"}'],
        ["match", t, '{"reference": "ref.png", "asset": "SM_Jug"}'], ["match", t, '{"reference": "ref.png", "asset": "SM_Jug"}'], ["match", t, '{"reference": "other.png", "asset": "SM_Jug"}'], ["match", t, '{"reference": "ref.png", "asset": "SM_Jug", "box": [0.1, 0.1, 0.9, 0.9], "inline": true}'], ["match", t, '{"reference": "ref.png"}'], ["match", t, "reference=none.png", "asset=SM_Jug"], ["match", t, "reference=text.png", "asset=SM_Jug"], ["match", t, "asset=SM_Jug"], ["match", t, "reference=ref.png", "asset=SM_Jag"], ["match", "none.star", "reference=ref.png"], ["match", "bad.star", "reference=ref.png"],
        ["brief", t], ["brief", t, '{"asset": "SM_Jug", "set": {"must": ["a handle at the side", "a round belly"], "size": [0.2, 0.14, 0.2], "tris": 9000, "reference": "ref.png", "score": {"all": 20}}}'], ["brief", t], ["export", t, "out"], ["review", t, "asset=SM_Jug"], ["brief", t, '{"asset": "SM_Jug", "set": {"odd": 1}}'], ["brief", t, '{"asset": "SM_Jug", "set": {"score": 200}}'], ["brief", t, '{"asset": "SM_Jug", "set": {"reference": "none.png"}}'], ["brief", t, '{"asset": "SM_Jug", "set": 3}'],
        ["brief", t, '{"asset": "SM_Jug", "met": {"a handle at the side": {"part": "Clay"}}}'], ["brief", t, '{"asset": "SM_Jug", "met": {"a handle at the side": {"part": "Gold"}}}'], ["brief", t, '{"asset": "SM_Jug", "met": {"wings": {"part": "Clay"}}}'], ["brief", t, '{"asset": "SM_Jug", "drop": {"a round belly": "ok"}}'], ["brief", t, '{"asset": "SM_Jug", "drop": {"a round belly": "the customer asked for a slim one on Tuesday"}}'], ["match", t, '{"reference": "ref.png", "asset": "SM_Jug"}'], ["brief", t], ["export", t, "out"], ["export", t, "out", "SM_Lamp"], ["export", t, "out", "SM_Jug"], ["review", t],
        ["brief", "none.star"], ["brief", "../x.star"], ["brief", t, '{"set": {"must": ["a thing"]}}'], ["brief"],
        ["snap", t], ["snap", t], ["snap", t, "label=first"], ["snap", t, "against=nothing"], ["snap", t, "against=HEAD"], ["snap", "none.star"], ["snap", "bad.star"], ["snap", "empty.star"], ["snap", "crate.glb"], ["snap"], ["diff", t, "snap"], ["diff", "HEAD", t], ["diff", "art/crate.star", "snap"]])
    same_files("judged")
    for s in sides:
        for g in (["init", "-q"], ["add", "things.star"], ["-c", "user.name=x", "-c", "user.email=x@x", "commit", "-qm", "x"]): subprocess.run(["git", *g], cwd=s.root, env=s.env, check=True, capture_output=True)
        open(s.root + "/things.star", "w").write(THINGS.replace("(.03, .2), (0, .2)]", "(.04, .24), (0, .24)]").replace("(.1, .1, .2)", "(.1, .1, .25)"))
    each([["snap", t, "keep=false"], ["snap", t, "against=HEAD", 'meant=["SM_Jug"]'], ["snap", t, "against=first", "keep=false"], ["snap", t, "against=1"], ["diff", t, "HEAD"], ["diff", "snap", t], ["snap", t, "against=HEAD", "label=second"], ["snap", "art/crate.star", "against=HEAD"], ["match", t, '{"reference": "ref.png", "asset": "SM_Jug"}'], ["brief", t], ["review", t]])
    for s in sides:
        for f in ("snap/things/snaps.json",): open(f"{s.root}/.relay-art/{f}", "w").write("{[")
        open(s.root + "/art.brief.json", "w").write("[1,")
    each([["snap", t], ["brief", t], ["export", t, "out"], ["review", t, "asset=SM_Jug"], ["brief", t, '{"asset": "SM_Jug", "set": {"must": ["a thing"]}}']])
    same_files("judged again")

def lines():
    lin = []
    for s in sides:
        p, path, l = s.serve("lines.sock")
        lin.append([p, path, l])
    many, rng = 4000, random.Random(5)
    seeds = [json.dumps(q) for q in ({"op": "ping"}, {"op": "now", "recipe": "a.star", "id": 3}, {"op": "spec", "topic": "nothing", "id": [1, {"a": None}]}, {"op": "build", "recipe": "art/crate.star", "root": "{ROOT}", "id": 1.50}, {"op": "query", "recipe": "art/crate.star", "root": "{ROOT}", "q": {"bbox": "SM_Crate"}},
        {"op": "export", "recipe": "art/crate.star", "dir": "../x", "root": "{ROOT}"}, {"op": "build", "recipe": "x", "root": "{ROOT}", "cache": "/somewhere/else"}, {"op": "ping", "cache": "/somewhere/else"})]
    raw = [b"[]", b"3", b"null", b"\"x\"", b"{}", b"{\"op\": 3}", b"[" * 200, b"{\"op\":\"ping\",\"id\":" + b"[" * 120 + b"]" * 120 + b"}", b"{\"op\":\"ping\"}\r", b" \t ", b"", "\u00a0".encode(), b"{\"op\":\"ping\",\"id\":1e999}", b"{\"op\":\"p\\u0000ing\"}", b"{\"op\":\"ping\",\"op\":\"now\"}", b"{\"op\":\"ping\",\"id\":\"\\ud800\"}", b"\x00"]
    for i in range(many):
        t = bytearray(rng.choice(seeds).encode())
        for _ in range(rng.choice([0, 1, 1, 2, 3, 8])):
            at = rng.randrange(len(t) + 1)
            k = rng.randrange(5)
            if k == 0 and at < len(t): del t[at]
            elif k == 1: t[at:at] = rng.choice([b"{", b"}", b"[", b"]", b",", b":", b'"', b"\\", b"0", b"-", b"\\u12", "ü".encode(), b"\t", b"\x7f", b"1e5"])
            elif k == 2: del t[at:]
            elif k == 3 and at < len(t): t[at] = rng.randrange(32, 127)
            elif at < len(t): t[at:at] = t[at:at + rng.randrange(9)]
        if b"shutdown" not in t: raw.append(bytes(t).replace(b"\n", b""))
    n = heard = 0
    for r in raw:
        said = []
        for s, l in zip(sides, lin):
            q = r.replace(b"{ROOT}", s.root.encode())
            # Behind each a question of our own: what has no answer is seen, and what broke the order of the two.
            l[2].put(q + b"\n" + b'{"op":"now","recipe":"","id":"next"}\n')
            got = []
            while True:
                x = l[2].get()
                if x is None: l[2] = Line(l[1]); got.append("closed"); break
                if x.endswith('"id":"next"}'): break
                got.append(s.plain(x))
            said.append(got)
        n += 1
        heard += len(said[0])
        if "not in C yet" in str(said[1]): LATER[0] += 1
        elif said[0] != said[1]: bad.append(f"line {r[:200]!r}\n    {str(said[0])[:700]}\n  C {str(said[1])[:700]}")
    told.append("lines")
    # What is no text closes the line; in pieces, two in one, and the last without an end.
    odd = [[b"\xff\xfe\n"], [b'{"op":', b'"now","recipe":"","id":1}', b"\n"], [b'{"op":"now","recipe":"","id":1}\n{"op":"now","recipe":"","id":2}\n'], [b'{"op":"now","recipe":"","id":1}'], [b"\n\n\n"], [], [b'{"op":"now","recipe":"","id":1}\n\xff\n{"op":"now"}\n']]
    for pieces in odd:
        said = []
        for s, l in zip(sides, lin):
            x = Line(l[1])
            for b in pieces: x.put(b); time.sleep(.02)
            x.s.shutdown(socket.SHUT_WR)
            got = []
            while (y := x.get()) is not None: got.append(s.plain(y))
            x.close()
            said.append(got)
        alike(f"in pieces {pieces}", *said)
    # Many at once, and some that go away in the middle.
    for s, l in zip(sides, lin):
        xs = [Line(l[1]) for _ in range(40)]
        for i, x in enumerate(xs): x.put(json.dumps({"op": "build", "recipe": "art/crate.star", "root": s.root, "id": i}).encode() + b"\n")
        for x in xs[::3]: x.close()
        ids = [json.loads(x.get())["id"] for i, x in enumerate(xs) if i % 3]
        alike(f"{s.name}: 40 at once", [i for i in range(40) if i % 3], ids)
        [x.close() for x in xs]
    # A second daemon at the same place says that there is one, and does nothing.
    both("a second daemon", lambda s: s.run(["serve"], RELAY_ART_SOCKET=s.top + "/run/lines.sock"))
    both("another cache", lambda s: s.run(["build", "art/crate.star"], RELAY_ART_SOCKET=s.top + "/run/lines.sock", XDG_CACHE_HOME=s.top + "/cache2"))
    for s, l in zip(sides, lin):
        l[0].send_signal(signal.SIGTERM)
        alike(f"{s.name}: ends when the machine says so", (0, False), (l[0].wait(20), os.path.exists(l[1])))
    print(f"lines: {n} spoilt and whole, {heard} answers")

def mcp():
    said = []
    calls = [("initialize", {"protocolVersion": "2025-11-25"}), ("initialize", {"protocolVersion": "1999"}), ("initialize", None), ("ping", None), ("tools/list", {}), ("resources/list", {}), (None, None), ("tools/call", None), ("tools/call", {"name": "art_"}), ("tools/call", {"name": "bash"}), ("tools/call", {"name": "art_nothing", "arguments": {}}),
        ("tools/call", {"name": "art_spec", "arguments": {"topic": "show"}}), ("tools/call", {"name": "art_build", "arguments": {"recipe": "art/crate.star"}}), ("tools/call", {"name": "art_build", "arguments": {"recipe": "art/crate.star", "root": "/etc", "op": "export", "write_roots": ["/"]}}), ("tools/call", {"name": "art_build", "arguments": 3}), ("tools/call", {"name": "art_check", "arguments": {"path": "crate.glb"}, "_meta": {"progressToken": 5}}),
        ("tools/call", {"name": "art_query", "arguments": {"recipe": "art/crate.star", "q": {"bbox": "SM_Crate"}}}), ("tools/call", {"name": "art_export", "arguments": {"recipe": "art/crate.star", "dir": "/tmp"}}), ("tools/call", {"name": "art_show", "arguments": {"path": "art/crate.star"}})]
    text = b"not JSON\n\n[]\n3\n"
    for i, (m, p) in enumerate(calls):
        q = {"jsonrpc": "2.0", "id": [i, f"a{i}", None][i % 3]}
        if m: q["method"] = m
        if p is not None: q["params"] = p
        text += json.dumps(q).encode() + b"\n"
    text += b'{"jsonrpc":"2.0","method":"notifications/initialized"}\n{"id":1,"method":"ping"}'
    for s in sides:
        r = subprocess.run([s.program, "mcp"], cwd=s.root, env=s.env, input=text, capture_output=True, timeout=120)
        said.append((r.returncode, s.plain(r.stdout.decode().replace('\\"', '"')).split("\n"), s.plain(r.stderr.decode())))
    a, b = said
    alike("mcp: how it ends, how many lines", (a[0], len(a[1]), a[2]), (b[0], len(b[1]), b[2]))
    for i, (x, y) in enumerate(zip(a[1], b[1])): alike(f"mcp line {i}", x, y)
    both("mcp: no such folder", lambda s: s.run(["mcp", "--root", s.top + "/none"]))
    both("mcp: what is no text", lambda s: subprocess.run([s.program, "mcp"], cwd=s.root, env=s.env, input=b"\xff\n", capture_output=True, timeout=60).returncode)
    for s in sides: s.run(["stop", "force=true"])

SLOW = 'import_ = 1\na = Asset("SM_Slow")\na.box((1, 1, 1), (0, 0, .5), "Stone")\na.texture({"Stone": tex.like("stone")}, size=2048)\na.done()\n'
def recipes():
    """The recipes of the repository (RECIPES=a,b: only those): everything in them looked at, drawn, reviewed, kept and told apart. Slow, so asked for by name."""
    want = [w for w in os.environ.get("RECIPES", "").split(",") if w]
    names = sorted(f for f in os.listdir(CRATE + "/recipes") if f.endswith(".star") and (not want or f[:-5] in want))
    if not names: raise SystemExit("no such recipe")
    for s in sides: shutil.copytree(CRATE + "/recipes", s.root + "/recipes", dirs_exist_ok=True)
    for f in names:
        r, n, late = "recipes/" + f, len(told), LATER[0]
        a, _ = both(f"build {f}", lambda s: (lambda r: (r[0], re.sub(r'"(cached|unfinished)":(true|false),', "", r[1]), r[2]))(s.run(["--local", "build", r], timeout=int(os.environ.get("LONG", 900)))))
        all_ = re.findall(r'"asset":"([^"]+)"', a[1])
        asks = [["view", r, x, "--size", "160"] for x in all_[:12]] + [["view", r, x, "--size", "160", "--overlay", "parts"] for x in all_[:3]] + [["render", r, json.dumps({"of": [x], "size": 64, "samples": 2})] for x in all_[:3]]
        asks += [["review", r, "asset=" + x] for x in all_[:3]] + [["snap", r, "label=a"], ["snap", r, "label=b"], ["query", r, '{"parts": "all"}'], ["film", r, "size=64", "frames=2"]]
        # Every picture the recipe itself asks for, small: what it says of all that is in it with them.
        asks += [["render", r, json.dumps({"name": x, "size": [48, 27], "samples": 2, "draft": True})] for x in re.findall(r'^render\("([^"]+)"', open(CRATE + "/" + r).read(), re.M)]
        for x in asks: both(" ".join(x), lambda s: s.run(["--local", *x], timeout=int(os.environ.get("LONG", 900))))
        print(f"{f}: {len(all_)} things, {len(told) - n} held, {LATER[0] - late} not in C yet; {len(re.findall("with nothing that holds it", "".join(HEARD)))} notes of what nothing holds", flush=True); HEARD.clear()
    same_files("recipes")

def seen():
    """The pictures MCP sends, and what sends none. None of them is wider than is sent (2048): how those are made smaller is held in tests/c_view.rs."""
    things()
    t = "things.star"
    calls = [("view", {"recipe": t, "asset": "SM_Lamp", "size": 96}), ("view", {"recipe": t, "asset": "SM_Lamp", "size": 3000}), ("view", {"recipe": t, "asset": "SM_Jag"}), ("view", {}),
        ("render", {"path": t, "of": ["SM_Lamp"], "size": 48, "samples": 1}), ("render", {"path": t, "name": "Both"}), ("render", {"path": t, "of": ["SM_Lamp"], "size": [2400, 64], "samples": 1}), ("render", {"path": "none.star"}),
        ("effect", {"kind": "smoke", "out": "fx/smoke.png", "frames": 4, "size": 256}), ("effect", {"kind": "smok"}), ("film", {"path": t, "figure": "Fire", "size": 48, "frames": 3}),
        ("diff", {"a": t, "b": "art/crate.star", "picture": True}), ("match", {"path": t, "asset": "SM_Lamp", "reference": ".relay-art/renders/SM_Lamp.png"}), ("match", {"path": t, "asset": "SM_Lamp", "reference": "none.png"}),
        ("snap", {"path": t, "label": "one"}), ("review", {"path": t, "asset": "SM_Lamp"}), ("brief", {"path": t, "asset": "SM_Lamp"})]
    mcp_seen("seen", calls)
def mcp_seen(name, calls):
    text = b"".join(json.dumps({"jsonrpc": "2.0", "id": i, "method": "tools/call", "params": {"name": "art_" + n, "arguments": a}}).encode() + b"\n" for i, (n, a) in enumerate(calls))
    said = []
    for s in sides:
        r = subprocess.run([s.program, "mcp"], cwd=s.root, env=s.env, input=text, capture_output=True, timeout=600)
        said.append([json.loads(x) for x in r.stdout.decode().splitlines()])
    alike(name + ": every call is answered", (len(calls), len(calls)), tuple(map(len, said)))
    sent, most = 0, 0
    for (n, a), *two in zip(calls, *said):
        each_ = [r.get("result", r).get("content", []) for r in two]
        x, y = ([p["data"] for p in c if p.get("type") == "image"] for c in each_)
        for p in x:
            w = base64.b64decode(p)[16:24]; sent += 1; most = max(most, int.from_bytes(w[:4], "big"), int.from_bytes(w[4:], "big"))
        alike(f"{name}: {n} {a}: its pictures", [hashlib.sha256(p.encode()).hexdigest() for p in x], [hashlib.sha256(p.encode()).hexdigest() for p in y])
        words = [s.plain(json.dumps([p for p in c if p.get("type") != "image"]).replace('\\"', '"')) for s, c in zip(sides, each_)]
        alike(f"{name}: {n} {a}", *words)
    print(f"{name}: {sent} pictures sent, the longest side {most}")
    if not sent: raise SystemExit(name + ": no picture was sent, so nothing was compared")
    for s in sides: s.run(["stop", "force=true"])

MOVES = ["SK_Man", "SK_Worm", "SK_Girl", "SK_Knight", "SK_Bot", "SK_Still", "SK_Gown", "SK_Slacks", "Ball_Falls"]
FFMPEG = '#!/bin/sh\n# Stands for ffmpeg: its film is the words it was given, but for the file\'s name, and a sum of all the frames.\nfor last; do :; done\nif [ -n "$SAYS" ]; then /usr/bin/cat > /dev/null; echo "$SAYS" >&2; exit 1; fi\n{ n=$#; i=0; for w; do i=$((i+1)); [ $i = $n ] || echo "$w"; done; /usr/bin/sha256sum; } > "$last"\n'
def moved_ready():
    """The bodies as files, made by the Rust once and kept beside its program: what is compared is what is asked of them. Spoilt ones are made of those."""
    text = open(CRATE + "/c/service/moves.star").read()
    kept = os.path.join(os.path.dirname(RUST), "moves-" + hashlib.sha256(text.encode()).hexdigest()[:16])
    os.makedirs(kept, exist_ok=True)
    for s in sides:
        s.exact = True
        for d in ("fake", "none", "tools"): os.makedirs(f"{s.top}/{d}", exist_ok=True)
        open(f"{s.top}/fake/ffmpeg", "w").write(FFMPEG); os.chmod(f"{s.top}/fake/ffmpeg", 0o755)
        open(s.root + "/moves.star", "w").write(text)
        shutil.copy(CRATE + "/tests/c_fig/body.fbx", s.root + "/body.fbx")
    r = sides[0]
    for n in MOVES:
        if not os.path.exists(f"{kept}/{n}.glb"):
            c, o, e = r.run(["--local", "convert", "moves.star", "made.glb", "figure=" + n], timeout=int(os.environ.get("LONG", 900)))
            if c: raise SystemExit(f"{n} was not made: {o} {e}")
            os.replace(r.root + "/made.glb", f"{kept}/{n}.new"); os.replace(f"{kept}/{n}.new", f"{kept}/{n}.glb")
    for s in sides: shutil.rmtree(s.root + "/.relay-art", ignore_errors=True)
    rng = random.Random(11)
    for s in sides:
        for n in MOVES: shutil.copy(f"{kept}/{n}.glb", s.root)
    worm, fbx = open(kept + "/SK_Worm.glb", "rb").read(), open(CRATE + "/tests/c_fig/body.fbx", "rb").read()
    size = int.from_bytes(worm[12:16], "little")
    odd = {"cut.glb": worm[:4000], "none.fbx": b"", "text.glb": b"no model", "UPPER.GLB": worm, "in.dots.glb": worm, "cut.fbx": fbx[:3000]}
    for i in range(24):
        # Letters of its JSON and numbers of its parts changed.
        w = bytearray(worm if i % 3 else fbx)
        for _ in range(rng.choice([1, 2, 6])):
            at = rng.randrange(20, 20 + size) if i % 3 else rng.randrange(27, len(w))
            w[at] = rng.choice(b"0123456789-.[]{},") if i % 3 else rng.randrange(256)
        odd[f"spoilt{i}.{'glb' if i % 3 else 'fbx'}"] = bytes(w)
    for s in sides:
        for n, b in odd.items(): open(f"{s.root}/{n}", "wb").write(b)
    return list(odd)
def j(v): return json.dumps(v)
def moved_asked(where, clip, bones, odd=True):
    """What is asked of one figure. `where`: the words that name it, a file or a recipe's."""
    path, own = where[0], where[1:]
    more = lambda **v: [j({**dict(w.split("=") for w in own), **v})]
    b, c = bones[0], bones[-1]
    out = [["rig", path, *own], ["film", path, *more(size=120)], ["film", path, *more(rest=True, size=200, paint="bones")]]
    if not clip: return out
    out += [["rig", path, *more(clip=clip)], ["rig", path, *more(clip=clip, bones=bones, timing=True, contacts=[{"a": b, "b": c, "within": .5}, {"a": c + "+0,.1,0", "b": b + "^0,0,.2", "from": .1, "to": .4}])],
        ["film", path, *more(clip=clip, size=90)], ["film", path, *more(clip=clip, size=100, frames=3, views=["front", "back", "60/-30"], paint="weights", follow=True)], ["film", path, *more(clip=clip, size=160, onion=True, frames=4, trails=[c, b + ".tip"])]]
    if odd: out += [["film", path, *more(clip=clip, size=128, times=[.1, .25], near=[c, .25], shutter=.5)], ["film", path, *more(clip=clip, video=True, size=100, views="side")]]
    return out
def held(asks, **env):
    # ASK=a|b: only those with one of these in them.
    only = [a for a in os.environ.get("ASK", "").split("|") if a]
    for w in asks:
        if not only or any(a in " ".join(w) for a in only): both(" ".join(w), lambda s: s.run(["--local", *w], timeout=int(os.environ.get("LONG", 900)), **env))
def moved():
    """What moves: `rig`, `film` of a figure, `convert`, of files. The real ffmpeg, one that hands back what it is given, one that fails, and none."""
    odd = moved_ready()
    man, cut = "SK_Man.glb", "clip=Cut"
    each_ = [("SK_Man.glb", "Cut", ["pelvis", "head", "hand_r"]), ("SK_Worm.glb", "Nod", ["a", "c"]), ("SK_Girl.glb", "Walk", ["head", "foot_l"]), ("SK_Knight.glb", "Sit", ["pelvis", "hand_l"]), ("SK_Bot.glb", "Fly", ["root"]), ("SK_Still.glb", None, ["head"]), ("Ball_Falls.glb", "Ball_Falls", ["root"]), ("body.fbx", "Walk", ["Hips", "Leg"])]
    for f, c, b in each_: held(moved_asked([f], c, b))
    held([["rig", man, "clip=" + c, "timing=true"] for c in ("Walk", "Wave", "Odd", "Jump")] + [["rig", "SK_Knight.glb", "clip=Again"], ["rig", "SK_Knight.glb", "clip=Walk"], ["rig", "SK_Girl.glb", "clip=Stand"]])
    # Asked wrongly, or oddly.
    held([["rig", man, "clip=Run"], ["rig", man, "clip="], ["rig", "none.glb"], ["rig", "none.fbx"], ["rig", "../x.glb"], ["rig", "/etc/x.glb"], ["rig", ".glb"], ["rig", "crate.glb"], ["rig", "crate.glb", "clip=x"], ["rig", man, "tree=true"], ["rig", man, "tree=1"], ["rig", man, "clip=Cut", "bones=pelvis, head"],
        ["rig", man, cut, "bones=nothing"], ["rig", man, cut, "bones=hand_"], ["rig", man, j({"clip": "Cut", "bones": ["head", "head", "t"], "times": [0, .2, 9, -1]})], ["rig", man, j({"clip": "Cut", "times": [0, .2]})], ["rig", man, j({"clip": "Cut", "times": ["x", 3e38, .1], "bones": ["head+0,0,.2", 3]})],
        ["rig", man, j({"clip": "Cut", "contacts": [{"a": "head"}]})], ["rig", man, j({"clip": "Cut", "contacts": [{"b": "head"}]})], ["rig", man, j({"clip": "Cut", "contacts": [3]})], ["rig", man, j({"clip": "Cut", "contacts": []})], ["rig", man, j({"clip": "Cut", "contacts": [{"a": "head", "b": "hed"}]})], ["rig", man, j({"clip": "Cut", "contacts": [{"a": "head", "b": "root", "from": 3, "to": -2, "within": 1}]})],
        ["rig", man, "timming=true"], ["rig", man, "time=3"], ["rig", man, "figure=X"], ["rig", man, j({"clip": 3})], ["rig", "art/crate.star"], ["rig", "none.star"], ["rig", "bad.star"], ["rig", "moves.star"], ["rig", "moves.star", "figure=SK_X"], ["rig"],
        ["film", man, "size=80"], ["film", man, "clip=Run"], ["film", "none.glb"], ["film", "../x.glb"], ["film", "crate.glb"], ["film", "crate.glb", "paint=weights", "size=64"], ["film", man, cut, "paint=clay"], ["film", man, cut, "size=64", j(3)], ["film", man, j({"clip": "Cut", "size": 64, "paint": {"bones": None}})], ["film", man, j({"clip": "Cut", "size": 64, "paint": None})],
        ["film", man, cut, "views=left"], ["film", man, cut, "views=side, front,top", "size=64"], ["film", man, cut, "views=solid", "size=64"], ["film", man, j({"clip": "Cut", "views": ["40", "-70/95", "three-quarter", "top"], "size": 64})], ["film", man, j({"clip": "Cut", "views": ["40/"], "size": 64})], ["film", man, j({"clip": "Cut", "views": ["1"] * 7, "size": 64})], ["film", man, j({"clip": "Cut", "views": ["1"] * 6, "size": 1024, "frames": 32})],
        ["film", man, cut, "near=nose"], ["film", man, cut, "near=3"], ["film", man, cut, "near=[]"], ["film", man, cut, 'near=["head"]', "size=64"], ["film", man, cut, 'near=["head", 900]', "size=64"], ["film", man, cut, 'near=["head", "x"]', "size=64"], ["film", man, "rest=true", "near=head", "size=64"], ["film", man, "rest=true", "near=hed"],
        ["film", man, cut, "shutter=5"], ["film", man, cut, "shutter=-1"], ["film", man, cut, "shutter=x"], ["film", man, cut, "shutter=[1.50]"], ["film", man, cut, "shutter=true", "size=64"], ["film", man, cut, "shutter=false", "size=64"], ["film", man, cut, "shutter=4", "size=64", "frames=2"], ["film", man, cut, "trails=nose"], ["film", man, cut, "trails=hand_r.tip.tip", "size=64"], ["film", man, cut, "trails=hand_l.tip,head", "size=64"], ["film", man, cut, "trails=x.tip"],
        ["film", man, cut, "frames=1", "size=64"], ["film", man, cut, "frames=0", "size=64"], ["film", man, cut, "frames=99", "size=64"], ["film", man, cut, "frames=2.0", "size=64"], ["film", man, cut, "between=[.1,.3]", "size=64"], ["film", man, cut, "between=[.3]", "size=64"], ["film", man, cut, "between=[.3,.1]", "frames=2", "size=64"], ["film", man, j({"clip": "Cut", "times": [i / 40 for i in range(40)], "size": 64})], ["film", man, cut, "times=[-1,99]", "size=64"],
        ["film", man, cut, "size=5000", "frames=2"], ["film", man, cut, "size=1", "frames=2"], ["film", man, cut, "size=-3", "frames=2"], ["film", man, cut, "out=x.jpg"], ["film", man, cut, "out=pic/one.PNG", "size=64"], ["film", man, cut, "out=../x.png", "size=64"], ["film", man, cut, "out=.png", "size=64"], ["film", man, "rest=true", "out=still.png", "size=64"], ["film", man, "rest=true", "video=true", "size=64"], ["film", man, "rest=true", "out=x"], ["film", man, "rest=true", cut, "size=64"], ["film", man, cut, "camera=3"], ["film", man, cut, "follow=true", "onion=true", "size=64"],
        ["film", "moves.star"], ["film", "moves.star", "figure=SK_X"], ["film", "art/crate.star"]])
    held([["rig", f] for f in odd] + [["film", f, "size=64"] for f in odd] + [["convert", f, "x/" + f + ".glb"] for f in odd] + [[w, f] for w in ("check", "show") for f in [e[0] for e in each_] + ["crate.glb", *odd]])
    video = ["film", man, cut, "video=true", "size=100"]
    fake, none = {"PATH": "{TOP}/fake"}, {"PATH": "{TOP}/none"}
    held([video, video + ["shutter=true"], video + ["out=a.mp4"], video + ["out=a.png"], video + ["views=side,top,front,back"], ["film", man, "clip=Walk", "video=true", "size=2000", "follow=true"], ["film", "SK_Worm.glb", "video=true", "size=97"], ["film", "body.fbx", "video=true", "size=3", "paint=bones"], video + ["out=../a.mp4"]], **fake)
    # Longer than eight seconds; no whole number of thirtieths; and so many frames that a picture is smaller than was asked.
    held([["film", "SK_Bot.glb", "clip=Long", "video=true", "size=100", "shutter=true"], ["film", "SK_Gown.glb", "clip=Walk", "video=true", "size=100", "shutter=2"], ["film", "SK_Bot.glb", "clip=Long", "video=true", "size=720", "views=side,front,top"]], **fake)
    held([video[:4] + ["size=60"], video + ["out=b.mp4", "views=side"], video + ["out=b.png", "size=96", "views=side"], video + ["out=b.webm"]], **none)
    held([video + ["views=side"]], SAYS="this one can not: €uro", **fake)
    held([["convert", man, "o/man.glb"], ["convert", man, "o/turned.glb", "turn=90"], ["convert", man, "o/large.glb", "scale=2.5", "turn=-33.3"], ["convert", man, "o/two.glb", "clips=[\"Walk\",\"Cut\"]"], ["convert", man, "o/one.glb", "clips=Odd"], ["convert", man, "o/none.glb", "clips=[\"Run\"]"], ["convert", man, "o/twice.glb", "clips=Cut, Cut"],
        ["convert", man, "x.fbx"], ["convert", man, "x.GLB"], ["convert", man], ["convert", man, "../x.glb"], ["convert", man, "x.glb", "scale=0"], ["convert", man, "x.glb", "scale=-1"], ["convert", man, "x.glb", "scale=x", "turn=[]"], ["convert", "none.glb", "x.glb"], ["convert", "crate.glb", "o/crate.glb"], ["convert", "body.fbx", "o/body.glb"], ["convert", "body.fbx", "o/small.glb", "scale=.01"],
        ["convert", "SK_Girl.glb", "o/girl.glb", "turn=180"], ["convert", "SK_Worm.glb", "o/worm.glb", "scale=3"], ["convert", "SK_Bot.glb", "o/bot.glb"], ["convert", "Ball_Falls.glb", "o/ball.glb", "turn=10"], ["convert", "SK_Still.glb", "o/still.glb", "clips=Walk"], ["convert", "moves.star", "x.glb"], ["convert", "none.star", "x.glb"], ["convert", "art/crate.star", "x.glb"], ["convert", "o/turned.glb", "o/again.glb", "turn=-90"], ["rig", "o/large.glb"], ["convert"]])
    same_files("moved")
def bodies():
    """The same of a recipe's own figures (FIGURES=a,b: only those), as much of each as is asked for. Slow, so asked for by name."""
    want = [w for w in os.environ.get("FIGURES", "").split(",") if w]
    moved_ready()
    # On one shelf from one call to the next, as those who work with it have it.
    of = {"SK_Man": ("Cut", ["pelvis", "head", "hand_r"]), "SK_Worm": ("Nod", ["a", "c"]), "SK_Girl": ("Walk", ["head", "foot_l"]), "SK_Knight": ("Again", ["pelvis", "hand_l"]), "SK_Bot": ("Fly", ["root"]), "SK_Still": (None, ["head"]), "SK_Gown": ("Sit", ["pelvis", "calf_l"]), "SK_Slacks": ("Sit", ["pelvis", "foot_l"]), "Ball_Falls": ("Ball_Falls", ["root"])}
    for n in MOVES:
        if want and n not in want: continue
        c, b = of[n]
        held(moved_asked(["moves.star", "figure=" + n], c, b, False) + [["film", "moves.star", "figure=" + n, "size=64", "rest=true"], ["film", "moves.star", "figure=" + n, "clip=Run", "size=64"], ["convert", "moves.star", f"o/{n}.glb", "figure=" + n]])
    same_files("bodies")
def weighed_asks(path, own, clip, bone, odd=True):
    """What is asked of one body with bones as a thing to judge: a file, or a recipe's figure by the words that name it. Its parts are asked for first, for the questions about two of them."""
    said = json.loads(re.sub(r'(": ?)([,}])', r"\1 0\2", sides[0].run(["--local", "query", path, j({"parts": True, **own})], timeout=int(os.environ.get("LONG", 900)))[1]))
    names = [r[0] for r in said.get("parts", [])] or ["skin"]
    a, b, c = names[0], names[-1], names[len(names) // 2]
    q = lambda **v: ["query", path, j({**v, **own})]
    of = [f"{k}={v}" for k, v in own.items()]
    out = [["review", path, *of], q(parts=True), q(sizes=True), q(sym=True), q(fit=[a, b]), q(fit=["body", c]), q(see=c), q(see="body"), q(see=[90, 0, 0])]
    if clip: out += [q(sweep=[a, b]), q(sweep=[c, a], clip=clip), q(sweep=[b, "body"]), q(fit=[a, b], clip=clip, time=.2), q(see=b, clip=clip, time=.3)]
    if odd: out += [["review", path, *of, "platform=mobile"], q(sweep=[a, b], clip="Nothing"), q(sweep=[a]), q(fit=[a, b], clip="Wlak"), q(fit=[a, "Never"]), q(fit=[a, b], time=.4), q(sym=b), q(sym=a, x=.05), q(see=3), q(see=c, camera={"turn": 140}, time=0.1), q(see="hand"), q(sizes=True, clip=clip or "x"), q(parts="all"), q(fit=[a, a])]
    look = {"path": path, "size": [200, 260], "samples": 4, "light": "product", "background": "#c8c8c8", "camera": {"turn": 25, "tilt": 8, "lens": 60}}
    who = own.get("figure")
    pic = f"ref-{who or path}.png"
    if who or path.endswith(".glb"):
        out += [["render", path, j({**({"of": [{"of": who, **({"clip": clip, "time": .3} if clip else {})}]} if who else {}), **{k: v for k, v in look.items() if k != "path"}, "out": pic})]]
        m = lambda **v: ["match", path, j({"reference": pic, **own, **v})]
        out += [m(), m(landmarks={"head_top": [.5, .1], "pelvis": [.5, .5], "sole_l": [.55, .93]})]
        if clip: out += [m(clip=clip, time=.3), m(clip=clip, landmarks={"head": [.5, .15], "hand_l": [.7, .5], "wrist_r": [.3, .5]}), m(clip="Nothing")]
        if odd: out += [m(landmarks={"nose": [.5, .1]}), m(landmarks={bone: [.5, .5], a: [.5, .4]}), m(time=.5, box=[.1, .1, .9, .9])]
    if who:
        b_ = lambda **v: ["brief", path, j({**own, **v})]
        out += [b_(set={"must": ["a body with its bones", "it moves", "a head on it"], "clips": [clip or "Walk", "Never"], "tris": 90000}), b_(met={"a body with its bones": {"bone": bone}}), b_(met={"it moves": {"clip": clip or "Walk"}}), b_(met={"it moves": {"clip": "Never"}}), b_(met={"a body with its bones": {"bone": "tail_99"}}), b_(met={"a head on it": {"part": a}}), b_(), ["review", path, *of], ["export", path, "out", who]]
    return out
WEIGHED = {"SK_Man": ("Walk", "head"), "SK_Worm": ("Nod", "a"), "SK_Girl": ("Walk", "head"), "SK_Knight": ("Walk", "pelvis"), "SK_Bot": ("Fly", "root"), "SK_Still": (None, "head"), "SK_Gown": ("Sit", "head"), "SK_Slacks": ("Sit", "head"), "Ball_Falls": ("Ball_Falls", "root")}
def few(all):
    want = [w for w in os.environ.get("FIGURES", "").split(",") if w]
    return [n for n in all if not want or n in want]
def weighed():
    """Bodies with bones judged, from their files: `review`, `match`, `query` of parts, and what says no to them."""
    odd = moved_ready()
    for n in few(MOVES): held(weighed_asks(n + ".glb", {}, *WEIGHED[n]))
    if few(["body.fbx"]):
        held(weighed_asks("body.fbx", {}, "Walk", "Hips"))
        held([[*w] for f in odd for w in (["review", f], ["query", f, '{"parts": true}'])] + [["snap", "SK_Man.glb"], ["brief", "SK_Man.glb"], ["review", "crate.glb"], ["query", "crate.glb", '{"parts": true}'], ["query", "crate.glb", '{"sweep": ["Oak", "Iron"]}'], ["query", "SK_Man.glb", '{"at": [0, 0, 1]}'], ["query", "SK_Man.glb", '{"bbox": true}']])
    same_files("weighed")
def weighed_bodies():
    """The same of a recipe's own figures (FIGURES=a,b: only those), with `brief`, `export` and `snap`. Slow, so asked for by name."""
    moved_ready()
    for n in few(MOVES): held(weighed_asks("moves.star", {"figure": n}, *WEIGHED[n], odd=n in ("SK_Worm", "SK_Man")))
    for s in sides: open(s.root + "/two.star", "w").write(TWO)
    held([["review", "two.star"], ["snap", "two.star"], ["snap", "two.star"], ["query", "two.star", '{"parts": true}'], ["query", "two.star", '{"sizes": "SK_A"}'], ["query", "two.star", '{"parts": "SK_B"}'], ["query", "two.star", '{"parts": "Hat"}'],
        ["brief", "two.star", '{"asset": "SK_A", "set": {"must": ["a hat"], "clips": ["Nod"]}}'], ["brief", "two.star", '{"asset": "SK_B", "set": {"must": ["a hat"], "clips": ["Nod", "Still"]}}'], ["brief", "two.star", '{"asset": "SM_C", "set": {"must": ["a lid"]}}'], ["brief", "two.star"], ["export", "two.star", "out"], ["review", "two.star"]])
    for s in sides:
        for g in (["init", "-q"], ["add", "two.star"], ["-c", "user.name=x", "-c", "user.email=x@x", "commit", "-qm", "x"]): subprocess.run(["git", *g], cwd=s.root, env=s.env, check=True, capture_output=True)
        open(s.root + "/two.star", "w").write(TWO.replace("rot=(30, 0, 0)", "rot=(50, 0, 0)").replace("(.2, .2, .1)", "(.24, .2, .1)"))
    held([["snap", "two.star"], ["snap", "two.star", "against=HEAD"], ["diff", "two.star", "HEAD"], ["review", "two.star"]])
    same_files("weighed bodies")
TWO = "".join('''
w = Figure("%s")
w.bone("root", at=(0, 0, 0))
w.bone("a", parent="root", at=(0, 0, .3))
w.bone("b", parent="a", at=(0, 0, .8))
w.bone("c", parent="b", at=(0, .1, 1.3))
w.cap("a", "b", .12)
w.cap("b", "c", %s)
w.add(solid.box((.2, .2, .1), bev=.01), "Hat", at="c")
w.add(solid.box((.1, .1, .3)), "Oak", at="b", bone="b")
w.done()
w.clip("Nod", .5).key(.25, "c", rot=(30, 0, 0))
w.clip("Still", .5).key(.25, "c", rot=(0, 0, 0))
''' % x for x in (("SK_A", ".09"), ("SK_B", ".07"))) + '''
c = Asset("SM_C")
c.box((.2, .2, .2), (0, 0, .1), "Oak")
c.done()
'''
def weighed_real():
    """Figures of real recipes (RECIPES=recipes/hero.star:SK_Hero:Walk,.. from the crate's folder)."""
    moved_ready()
    for w in os.environ["RECIPES"].split(","):
        rel, who, clip = (w.split(":") + [None, None])[:3]
        for s in sides: shutil.copytree(os.path.join(CRATE, os.path.dirname(rel)), os.path.join(s.root, os.path.dirname(rel)), dirs_exist_ok=True)
        held(weighed_asks(rel, {"figure": who}, clip or None, "head", False) + [["snap", rel]])
        print(f"{w}: so far {len(told)} held, {len(bad)} unlike", flush=True)
    same_files("weighed real")
def reached():
    """What was once said to be not in C yet, or is the nearest to it: places on a bone of a thing that stands still, skin over what is scanned, one piece of what was burst, figures beside things and files, and what is asked of a recipe's figure where an asset is meant."""
    moved_ready()
    for s in sides:
        s.exact = False
        for n in ("odd.star", "even.star"): open(f"{s.root}/{n}", "w").write(ODD)
        # How large a picture has it painted goes by the names of what it is of, and those of a body's things are put in late.
        open(f"{s.root}/fly.star", "w").write('f = Figure("SK_Fly")\nf.robot("drone", number="24")\nf.done()\nf.clip("Walk", loop=True).robot("walk")\n')
    look = lambda of, on=None, **v: ["render", "odd.star", j({"of": of, "size": 64, "samples": 2, **({"camera": {"on": on, "near": .3}} if on else {}), "out": "x.png", **v})]
    spots = ("SM_A+0,0,.1", "SM_A:.5", "SM_A@90", "SM_Burst_S01+0,.1,.1", "SM_Burst_S01@30", "root+0,0,.1", "hand_r+0,0,.1", "c:.5@20", "c+0,.1,0", "Nod")
    held([["check", "odd.star"]] + [look([o, "crate.glb"], w) for o in ("SM_A", "SM_Burst_S01", "SM_Hat", "SK_W", {"of": "SK_W", "clip": "Nod", "time": .2}, {"of": "even.star", "figure": "SM_A"}, {"of": "even.star", "figure": "SK_W"}, "SK_Man.glb") for w in spots]
        + [look([{"of": "SK_Man.glb", "clip": "Walk", "time": .3}, "body.fbx"]), look(["SM_Hat"], light="night"), look(["SM_Belt"]), look([{"of": "SM_A", "rest": True}]), look([{"of": "SM_A", "clip": "Nod"}])]
        + [["view", "odd.star", n, "--size", "128"] for n in ("SM_A", "SM_Burst", "SM_Burst_S01", "SM_Hat", "SM_Belt", "SK_W")] + [["view", "odd.star", n, "--size", "128", "--overlay", o] for n in ("SK_W", "SM_Painted", "SM_Painted_S01") for o in ("textured", "clay", "checker", "uv", "maps", "color", "normal", "orm", "ao", "rough", "metal", "height", "edge", "glow", "parts", "materials", "wear")]
        + [["query", "odd.star", j({**q, "asset": n})] for n in ("SK_W", "SM_Burst_S01") for q in ({"bbox": True}, {"at": [0, 0, .5]}, {"section": .5}, {"ray": [[0, -3, .5], [0, 1, 0]]}, {"layout": True}, {"physics": True}, {"parts": True}, {"sizes": True}, {"sym": True})]
        + [["render", "fly.star", j({"of": [{"of": "SK_Fly", "clip": "Walk"}], "size": n, "samples": 1})] for n in (260, 420)]
        + [["film", "odd.star", "figure=SM_A"], ["rig", "odd.star", "figure=SM_A"], ["rig", "odd.star", "figure=SK_W"], ["diff", "odd.star", "even.star", "--picture"], ["diff", "odd.star", "things.star"], ["match", "odd.star", "reference=x.png", "asset=SM_Burst_S01"], ["review", "odd.star"], ["review", "odd.star", "asset=SM_Burst_S01"], ["snap", "odd.star"], ["export", "odd.star", "out", "--force"], ["export", "odd.star", "god", "engine=godot"], ["export", "odd.star", "out"]])
    same_files("reached")
ODD = '''
material("Lamp", glow="#ffb860", power=12)
material("Pine", like="wood", color="#c8782c")
a = Asset("SM_A")
a.box((.4, .4, .4), (0, 0, .2), "Moss")
a.box((.1, .1, .4), (0, 0, .6), "Pine")
a.texture({"Moss": tex.mat(tex.like("turf"), tex.layer(grain="skin"))}, size=128)
a.done()
b = Asset("SM_Burst")
b.box((.4, .4, .4), (0, 0, .2), "Oak")
b.done(shatter=shatter(3))
t = Asset("SM_Painted")
t.box((.4, .4, .4), (0, 0, .2), "Oak")
t.texture({"Oak": tex.like("wood")}, size=64)
t.done(shatter=shatter(3))
h = Asset("SM_Hat")
h.add(cloth.rect(.2, .15, on=[solid.ball(.04, at=(0, 0, .15))], floor=0, time=.3), "Linen")
h.done()
g = Asset("SM_Belt")
g.add(forge.sword("arming"))
g.done()
w = Figure("SK_W")
w.bone("root", at=(0, 0, 0))
w.bone("a", parent="root", at=(0, 0, .3))
w.bone("b", parent="a", at=(0, 0, .8))
w.bone("c", parent="b", at=(0, .1, 1.3))
w.cap("a", "b", .12)
w.cap("b", "c", .09)
w.add(solid.box((.2, .2, .1), bev=.01), "Hat", at="c")
w.add(solid.ball(.05, at=(0, 0, 0)), "Lamp", at="a+0,-.2,.2")
w.texture({"Skin": tex.mat(tex.like("turf"), tex.layer(grain="skin")), "Hat": tex.like("iron")}, size=128)
w.done()
w.clip("Nod", .5).key(.25, "c", rot=(30, 0, 0))
'''
def films():
    """What MCP sends of a film, and that a bad ask sends none."""
    moved_ready()
    calls = [("film", {"path": "SK_Worm.glb", "size": 80}), ("film", {"path": "SK_Worm.glb", "rest": True}), ("film", {"path": "SK_Worm.glb", "video": True, "size": 96}), ("film", {"path": "SK_Worm.glb", "clip": "X"}), ("rig", {"path": "SK_Worm.glb"}), ("convert", {"path": "SK_Worm.glb", "out": "a.glb"})]
    mcp_seen("films", calls)

def ends():
    # Whose is what: a stop ends its own folder's calls, and the daemon once the others have what they wait for.
    for s in sides: open(s.root + "/slow.star", "w").write(SLOW); open(s.top + "/other/slow.star", "w").write(SLOW)
    out = []
    for s in sides:
        p, path, l = s.serve("ends.sock", RELAY_ART_THREADS="1")
        mine, theirs = Line(path), Line(path)
        mine.put(json.dumps({"op": "build", "recipe": "slow.star", "root": s.root, "id": "mine"}).encode() + b"\n")
        theirs.put(json.dumps({"op": "build", "recipe": "slow.star", "root": s.top + "/other", "id": "theirs"}).encode() + b"\n")
        for _ in range(400):
            v = json.loads(l.ask({"op": "stats"}))
            if len(v["calls"]) == 2: break
            time.sleep(.01)
        got = [s.plain(l.ask({"op": "shutdown", "root": s.root, "id": 9})), s.plain(mine.get())]
        v = json.loads(theirs.get())
        got += [v["ok"], v["id"], p.wait(30), os.path.exists(path)]
        out.append(got)
    alike("a stop beside another's call", *out)
    # Nobody waits any more: the call ends. And the daemon when it is told to, with word to who still waits.
    out = []
    for s in sides:
        shutil.rmtree(s.top + "/cache"); os.makedirs(s.top + "/cache")
        p, path, l = s.serve("ends.sock", RELAY_ART_THREADS="1")
        gone = Line(path)
        gone.put(json.dumps({"op": "build", "recipe": "slow.star", "root": s.root}).encode() + b"\n")
        time.sleep(.3)
        gone.close()
        left = None
        for _ in range(600):
            if not json.loads(l.ask({"op": "stats"}))["calls"]: left = "none"; break
            time.sleep(.05)
        still = Line(path)
        still.put(json.dumps({"op": "build", "recipe": "slow.star", "root": s.root, "id": 4}).encode() + b"\n")
        time.sleep(.3)
        a = json.loads(l.ask({"op": "shutdown", "force": True, "root": s.top, "id": 5}))
        out.append([left, a["stopping"], [x["call"] for x in a["left"]], a["card"], a["id"], s.plain(still.get() or "nothing"), p.wait(30), os.path.exists(path)])
    alike("who went away, and who was told", *out)
    out = []
    for s in sides:
        p, path, l = s.serve("idle.sock", "--idle-secs", "1")
        l.close()
        out.append((p.wait(20), os.path.exists(path)))
    alike("idle", *out)
    # A new build in the program's place: the daemon goes when nobody has a call.
    out = []
    for s in sides:
        d = s.top + "/program"; os.makedirs(d); shutil.copy2(s.program, d + "/relay-art")
        was, s.program = s.program, d + "/relay-art"
        p, path, l = s.serve("new.sock")
        s.program = was
        l.ask({"op": "ping"}); time.sleep(2.5)      # it has looked at its own file once: only after that is another one new
        shutil.copy2(was, d + "/new"); os.replace(d + "/new", d + "/relay-art")
        out.append((p.wait(20), os.path.exists(path)))
    alike("replaced", *out)
    # A --local call that was killed is told of by the next.
    for s in sides:
        os.makedirs(s.root + "/.relay-art", exist_ok=True)
        open(s.root + "/.relay-art/now.4194999.json", "w").write('{"op":"build","of":"x.star","secs":12,"gb":3.4,"now":"SM_X (3 s)"}')
        open(s.root + "/.relay-art/now.4194998.json", "w").write('{"op":')
    both("one that was killed", lambda s: (s.run(["--local", "build", "art/crate.star"]), sorted(f for f in os.listdir(s.root + "/.relay-art") if f.startswith("now."))))
    out = []
    for s in sides:
        shutil.rmtree(s.top + "/cache"); os.makedirs(s.top + "/cache")
        p = subprocess.Popen([s.program, "--local", "build", "slow.star"], cwd=s.root, env={**s.env, "RELAY_ART_THREADS": "1"}, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        time.sleep(.4); p.send_signal(signal.SIGTERM)
        o, e = p.communicate(timeout=30)
        # Its call may come to its end, and print that nobody waited, in the moment before the program goes: either may, in both programs.
        end = (143, b"") if p.returncode in (1, 143) and b'"ended":"nobody waited for it any more"' in o else (p.returncode, o)
        out.append((*end, re.sub(r"after about \d+ s, at: .*?\. It", "after about S s, at: W. It", s.plain(e.decode()))))
    alike("told to end", *out)

def children(pid):
    try: return [int(x) for t in os.listdir(f"/proc/{pid}/task") for x in open(f"/proc/{pid}/task/{t}/children").read().split()]
    except OSError: return []
def stop():
    # New in C: what stops the process that has a call costs that call and no other, and the recipe is kept.
    s = sides[1]
    p, path, l = s.serve("stop.sock")
    text = CRATE_STAR + SLOW.replace("SM_Slow", "SM_Bang")
    open(s.root + "/bang.star", "w").write(text)
    said, stopped = [], 0
    for how in (signal.SIGSEGV, signal.SIGABRT, signal.SIGKILL):
        shutil.rmtree(s.top + "/cache/relay-art/stopped", ignore_errors=True)
        here, other = Line(path), Line(path)
        here.put(json.dumps({"op": "build", "recipe": "bang.star", "root": s.root, "id": 2}).encode() + b"\n")
        for _ in range(3000):
            v = json.loads(l.ask({"op": "stats"}))
            if any("SM_Bang" in d for c in v["calls"] for d in c.get("doing", [])): break
            time.sleep(.005)
        other.put(json.dumps({"op": "build", "recipe": "art/crate.star", "root": s.root, "id": 1}).encode() + b"\n")
        # The one that has worked for a while; one that was started this moment makes something else. On a busy PC that takes its time.
        hit = None
        for _ in range(2000):
            for c in children(p.pid):
                try:
                    if b"asks" in open(f"/proc/{c}/cmdline", "rb").read() and sum(map(int, open(f"/proc/{c}/stat").read().rsplit(")", 1)[1].split()[11:13])) >= 5: hit = c; break
                except OSError: pass
            if hit: os.kill(hit, how); stopped += 1; break
            time.sleep(.005)
        if not hit: raise SystemExit(f"{how.name}: no program at work was found to stop, so nothing was tested")
        a = json.loads(here.get())
        said.append(a["error"]["message"] if not a["ok"] else "")
        alike(f"{how.name}: it is said, and why", True, all(w in said[-1] for w in ("SM_Bang", "stopped the program that worked on it", f"signal {int(how)} ", "/cache/relay-art/stopped/")))
        alike("and no other call has it", True, json.loads(other.get())["ok"])
        d = s.top + "/cache/relay-art/stopped"
        alike("its recipe is kept", [text], [open(f"{d}/{f}").read() for f in os.listdir(d) if f.endswith(".star")])
    alike("the daemon goes on", True, json.loads(l.ask({"op": "build", "recipe": "bang.star", "assets": ["SM_Crate"], "root": s.root}))["ok"])
    os.remove(s.root + "/bang.star")
    print(f"stop: {stopped} stopped on purpose: {said[0].replace(s.top, '{TOP}')}")
    p.send_signal(signal.SIGTERM); p.wait(20)

def halves(d): return [f for t, _, l in os.walk(d) for f in l if ".tmp" in f or ".part-" in f]
def held_by(pid): return int(re.search(r"VmRSS:\s+(\d+)", open(f"/proc/{pid}/status").read())[1])
def falls():
    """New in C: a program that makes mistakes when it is told to (trial.h). Whoever asked is told, nobody else has it, and nothing is left over."""
    s = sides[1]
    was, s.program = s.program, os.path.join(os.path.dirname(C), "trials")
    export = {"op": "export", "recipe": "art/crate.star", "dir": "falls", "root": s.root}
    query = {"op": "query", "recipe": "art/crate.star", "q": {"bbox": "SM_Crate"}, "root": s.root}
    out = s.root + "/falls"
    def whole():
        files = {f: open(f"{out}/{f}", "rb").read() for f in os.listdir(out)}
        json.loads(files["manifest.json"])
        return files
    # No more memory than this for the one that takes all of it: its own end, not the machine's.
    import resource
    p, path, l = s.serve("falls.sock")
    resource.prlimit(p.pid, resource.RLIMIT_AS, (3 << 30, 3 << 30))
    assert json.loads(l.ask(export))["ok"]
    good, told_, seen = whole(), 0, set()
    others = [Line(path) for _ in range(5)]
    for how in ("crash", "abort", "place", "deep", "exit", "kill", "memory", "forever"):
        for where in ("read", "start", "write", "move"):
            here = Line(path)
            for i, o in enumerate(others): o.put(json.dumps({**query, "id": i}).encode() + b"\n")
            here.put(json.dumps({**export, "id": "bad", "trial": f"{how}@{where}"}).encode() + b"\n")
            answers = [json.loads(o.get()) for o in others]
            alike(f"{how}@{where}: the others", [(True, i) for i in range(5)], [(a["ok"], a["id"]) for a in answers])
            if how == "forever":
                here.close()
                for _ in range(1000):
                    if not json.loads(l.ask({"op": "stats"}))["calls"]: break
                    time.sleep(.01)
                else: alike(f"{how}@{where}: nobody waits, so it ends", True, False)
            else:
                a = json.loads(here.get())
                alike(f"{how}@{where}: it is told", (False, True), (a["ok"], "stopped the program that worked on it" in a["error"]["message"]))
                kept = re.search(r"kept as (\S+)\.txt", a["error"]["message"])
                alike(f"{how}@{where}: and what is known is kept", True, bool(kept) and "how: " in open(kept[1] + ".txt").read())
                if how in ("crash", "abort", "place", "deep"): alike(f"{how}@{where}: with where it was", True, "addr2line -fpie relay-art 0x" in open(kept[1] + ".txt").read())
                told_ += 1
                here.close()
            alike(f"{how}@{where}: the files are whole", good, {k: v for k, v in whole().items() if k in good})
            alike(f"{how}@{where}: and it goes on", True, json.loads(l.ask(export))["ok"])
            alike(f"{how}@{where}: with nothing half", [], halves(s.root) + halves(s.top + "/cache"))
    alike("at most twenty are kept", True, len([f for f in os.listdir(s.top + "/cache/relay-art/stopped") if f.endswith(".txt")]) <= 20)
    # What holds the lines stays as it is over a thousand calls, some of clients that go before they are answered, one in fifty stopped.
    # Each process has three files there: how many processes wait is not always the same.
    fds = lambda: len(os.listdir(f"/proc/{p.pid}/fd")) - 3 * len(children(p.pid))
    for i in range(1200):
        if i == 200: time.sleep(.5); before = held_by(p.pid), fds()
        q = Line(path)
        q.put(json.dumps({**query, "id": i, **({"trial": "crash@start"} if i % 50 == 7 else {})}).encode() + b"\n")
        if i % 7: alike(f"call {i}", i % 50 != 7, json.loads(q.get())["ok"])
        q.close()
    time.sleep(.5)
    after = held_by(p.pid), fds()
    alike(f"memory and files after a thousand: {before}, {after}", True, after[0] < before[0] + 4096 and after[1] <= before[1] + 2)
    print(f"falls: {told_} told; the daemon held {before[0]} KB and {before[1]} files besides, after 1000 more {after[0]} KB and {after[1]}")
    # Killed at any moment while it writes, then the daemon itself: what is there is always whole, and no process stays.
    rnd = random.Random(3)
    hits = 0
    for i in range(60):
        q = Line(path)
        # Another size each time, so that there is something to write.
        q.put(json.dumps({**export, "id": i}).encode() + b"\n")
        time.sleep(rnd.random() * .02)
        for c in children(p.pid):
            try: os.kill(c, signal.SIGKILL); hits += 1
            except OSError: pass
        a = json.loads(q.get())
        alike(f"killed at a moment, {i}", (good, []), ({k: v for k, v in whole().items() if k in good}, halves(s.top + "/cache")))
        q.close()
    alike("it goes on after all of them", (True, []), (json.loads(l.ask(export))["ok"], halves(s.root)))
    q = Line(path)
    q.put(json.dumps({**export, "trial": "forever@move"}).encode() + b"\n")
    time.sleep(.3)
    were = children(p.pid)
    p.kill(); p.wait()
    for _ in range(500):
        if not any(os.path.exists(f"/proc/{c}") for c in were): break
        time.sleep(.01)
    alike("a daemon that was killed leaves no process", (True, []), (len(were) > 0, [c for c in were if os.path.exists(f"/proc/{c}")]))
    # What one was writing on the shelf goes with it: of one that is told to end, of all when the daemon ends, and of a daemon that was killed.
    cache = s.top + "/cache/relay-art"
    def begun(pids):
        for c in pids: open(f"{cache}/{'0' * 16}-{'0' * 40}.part-{c}-0", "w").write("half")
    def soon(what):
        for _ in range(500):
            if what(): return True
            time.sleep(.01)
        return False
    begun(were)
    p, path, l = s.serve("falls.sock")
    alike("a killed daemon's are gone when the next one begins", True, soon(lambda: not halves(cache)))
    q = Line(path)
    q.put(json.dumps({**export, "trial": "forever@move"}).encode() + b"\n")
    time.sleep(.3)
    were = children(p.pid)
    begun(were)
    q.close()
    alike("and of one that nobody waits for", True, soon(lambda: len(halves(cache)) == len(were) - 1))
    begun(were)
    p.send_signal(signal.SIGTERM); p.wait(20)
    alike("and of all when it ends", [], halves(cache))
    # A kept file that is spoilt or cut is found out and made again, by the next daemon too. What is painted is kept.
    open(s.root + "/painted.star", "w").write('p = Asset("SM_Painted")\np.box((.3, .3, .3), (0, 0, .15), "Stone")\np.texture({"Stone": tex.like("stone")}, size=1024)\np.done()\n')
    export = {"op": "export", "recipe": "painted.star", "dir": "painted", "root": s.root}
    out = s.root + "/painted"
    p, path, l = s.serve("falls.sock")
    assert json.loads(l.ask(export))["ok"]
    good, spoilt = whole(), 0
    p.send_signal(signal.SIGTERM); p.wait(20)
    for d, _, l_ in os.walk(s.top + "/cache/relay-art"):
        for f in l_:
            if "/stopped" in d: continue
            b = bytearray(open(f"{d}/{f}", "rb").read())
            if not b: continue
            if spoilt % 2: b = b[:len(b) // 2]
            else: b[len(b) // 2] ^= 0x55
            open(f"{d}/{f}", "wb").write(b); spoilt += 1
    p, path, l = s.serve("falls.sock")
    a = json.loads(l.ask(export))
    alike("spoilt kept files are not believed", (True, True, good), (spoilt > 0, a["ok"], {k: v for k, v in whole().items() if k in good}))
    alike("nor is a half left of the killed one", [], halves(s.root) if json.loads(l.ask({**export, "recipe": "art/crate.star", "dir": "falls"}))["ok"] else None)
    p.send_signal(signal.SIGTERM); p.wait(20)
    # What a recipe makes no more goes only when the new manifest is there: stopped before that, all that the old one names is there still.
    p, path, l = s.serve("falls.sock")
    lamp = CRATE_STAR + CRATE_STAR.replace("SM_Crate", "SM_Lid")
    fewer = {"op": "export", "recipe": "fewer.star", "dir": "fewer", "root": s.root}
    out = s.root + "/fewer"
    open(s.root + "/fewer.star", "w").write(lamp)
    assert json.loads(l.ask(fewer))["ok"]
    good = whole()
    open(s.root + "/fewer.star", "w").write(CRATE_STAR)
    a = json.loads(l.ask({**fewer, "trial": "crash@export"}))
    alike("stopped before its manifest, nothing is gone", (False, good), (a["ok"], {k: v for k, v in whole().items() if ".tmp" not in k}))
    a = json.loads(l.ask(fewer))
    alike("then what is made no more goes, and what was half written", (["SM_Lid.glb"], False, []), (a.get("removed"), "SM_Lid.glb" in whole(), halves(out)))
    p.send_signal(signal.SIGTERM); p.wait(20)
    # With no daemon, and by MCP: words, and the next line is answered.
    for how in ("crash", "kill", "memory"):
        q = subprocess.run([s.program, "--local", "brief", "art/crate.star", f"trial={how}@start"], cwd=s.root, env=s.env, stdin=subprocess.DEVNULL, capture_output=True, timeout=60, preexec_fn=lambda: resource.setrlimit(resource.RLIMIT_AS, (3 << 30, 3 << 30)))
        alike(f"--local {how}", (1, True), (q.returncode, b"stopped the program that worked on it" in q.stdout + q.stderr))
    m = subprocess.Popen([s.program, "mcp"], cwd=s.root, env=s.env, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    def tell(v): m.stdin.write(json.dumps(v).encode() + b"\n"); m.stdin.flush(); return json.loads(m.stdout.readline())
    call = lambda i, **a: {"jsonrpc": "2.0", "id": i, "method": "tools/call", "params": {"name": "art_build", "arguments": {"recipe": "art/crate.star", **a}}}
    alike("mcp", "2.0", tell({"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {}})["jsonrpc"])
    for i, how in enumerate(("crash", "exit", "kill")):
        a = tell(call(how, trial=f"{how}@line"))
        alike(f"mcp {how}", (how, True, True), (a["id"], a["result"]["isError"], "stopped the program that worked on it" in a["result"]["content"][0]["text"]))
        a = tell(call(i))
        alike(f"mcp after {how}", (i, False), (a["id"], bool(a["result"].get("isError"))))
    were = children(m.pid)
    m.stdin.close()
    alike("mcp ends", 0, m.wait(20)); m.stdout.close(); m.stderr.close()
    time.sleep(.2)
    alike("with its process", [], [c for c in were if os.path.exists(f"/proc/{c}")])
    s.run(["stop"])       # the one its first asks began: whatever is tried after this finds none
    print(f"falls: {hits} killed while they wrote, {spoilt} kept files spoilt")
    # What the other parts look at is as it was.
    for d in ("falls", "painted", "fewer"): shutil.rmtree(f"{s.root}/{d}")
    for f in ("painted.star", "fewer.star"): os.remove(f"{s.root}/{f}")
    s.program = was
# ---- the graphics card
def pixels(b):
    """A PNG's size, bits, channels and rows without their filters, or None for what is none."""
    if b[:8] != b"\x89PNG\r\n\x1a\n": return None
    at, z, head = 8, b"", None
    while at < len(b):
        n, k = struct.unpack(">I4s", b[at:at + 8])
        d = b[at + 8:at + 8 + n]
        if k == b"IHDR": head = struct.unpack(">IIBBBBB", d)
        elif k == b"IDAT": z += d
        elif k in (b"acTL", b"fdAT"): return None
        at += 12 + n
    w, h, bits, kind = head[:4]
    if bits < 8 or kind == 3: return None
    many = {0: 1, 2: 3, 4: 2, 6: 4}[kind]
    step, z = many * bits // 8, zlib.decompress(z)
    line, out, was = w * step, bytearray(), bytes(w * step)
    for y in range(h):
        f, r = z[y * (line + 1)], bytearray(z[y * (line + 1) + 1:(y + 1) * (line + 1)])
        for i in range(line if f else 0):
            a, u, c = (r[i - step] if i >= step else 0), was[i], (was[i - step] if i >= step else 0)
            p = a + u - c
            pa, pb, pc = abs(p - a), abs(p - u), abs(p - c)
            r[i] = (r[i] + (a if f == 1 else u if f == 2 else (a + u) // 2 if f == 3 else a if pa <= pb and pa <= pc else u if pb <= pc else c)) & 255
        out += r
        was = bytes(r)
    return (w, h, bits, many), (out if bits == 8 else [out[i] << 8 | out[i + 1] for i in range(0, len(out), 2)])
def apart(a, b):
    """How many numbers of two pictures differ and by how much at most; None where they are not of one kind."""
    x, y = pixels(a), pixels(b)
    if not x or not y or x[0] != y[0]: return None
    d = [abs(p - q) for p, q in zip(x[1], y[1]) if p != q]
    return len(d), max(d, default=0), len(x[1])
LIGHTS = ["studio", "product", "icon", "day", "sunset", "night", "soft", "hero", "forge", "moon", "crypt", "even", "none"]
KINDS = ["orb", "beam", "lightning", "stream", "ring", "aura", "shield", "flame", "leaves", "petals", "feathers", "ash", "snow", "rain", "dust", "splash", "water", "explosion"]
SMOKES = ["incense", "smoke", "steam", "chimney", "dust", "fire", "torch", "explosion", "magic"]
def card_asks():
    t = "things.star"
    two = [{"of": "SM_Jug"}, {"of": "SM_Lamp", "at": [.3, 0, 0], "yaw": 20}]
    o = [{"of": two, "light": p} for p in LIGHTS]
    o += [{"of": two, "mood": p} for p in ("saint", "hero", "forge", "moonlit", "crypt", "battle")]
    o += [{"of": ["SM_Lamp"], "background": {"mood": p}} for p in ("glow", "clouds", "cavern", "hall")]
    o += [{"of": two, "sky": p} for p in ("fair", "cumulus", "towering", "dawn", "dusk", "torn", "overcast", "storm", "clear", "night")]
    o += [{"of": two, "sky": {"kind": "fair", "air": p}} for p in ("clear", "soft", "misty", "valley", "sea")]
    o += [{"of": two, "effects": [{"kind": k, "size": .3, **({} if k == "aura" else {"at": [0, 0, .3]}), **({"to": [.4, 0, .1]} if k in ("beam", "lightning", "stream", "water") else {})}], "shutter": .5 if i % 2 else 0} for i, k in enumerate(KINDS)]
    o += [{"of": two, "smoke": {"from": [0, 0, .25], "kind": p, "size": .5}} for p in SMOKES]
    o += [{"of": two, "motes": p} for p in ("embers", "sparks", "dust", "ash", "snow")]
    o += [{"of": two, "floor": "shadow", "light": "product"}, {"of": two, "floor": "none"}, {"of": two, "floor": "#555555"}, {"of": two, "floor": {"mat": "T_Weave"}}, {"of": two, "fog": .3}, {"of": two, "haze": .4},
        {"of": two, "relief": True, "camera": {"tilt": 90, "flat": True}}, {"of": two, "relief": "unreal", "bits": 16}, {"of": two, "meter": 1, "light": "night"}, {"of": two, "meter": .5, "sky": {"kind": "dusk", "air": "misty"}}, {"of": two, "glow": True, "effects": ["Fire"]},
        {"of": ["SM_Jug"], "mats": {"M_Jug": {"glass": 1, "rough": 0}}, "caustics": True}, {"of": ["SM_Jug"], "mats": {"M_Jug": {"tile": "T_Weave"}}}, {"of": ["SM_Lamp"], "mats": {"Oak": {"coat": 1, "wear": "#998877", "dirt": "#221100"}}}, {"of": ["SM_Jug"], "mats": {"M_Jug": {"like": "gold", "rough": .2}}}, {"of": ["SM_Lamp"], "mats": {"Pane": {"glass": 1, "thin": True, "color": "#ff8844"}, "Oak": {"sheen": .8, "soft": .5}}, "caustics": True},
        {"of": [{"of": "SM_Lamp", "spin": [0, 0, 400], "speed": [2, 0, 0]}, {"of": "SM_Jug", "at": [.5, 0, 0]}], "shutter": .8, "camera": {"fstop": 1.2}}, {"of": two, "shutter": .5}, {"of": two, "crop": [.3, .2, .4, .4], "sky": "fair"}, {"of": two, "draft": True}, {"of": two, "draft": True, "sky": {"kind": "fair", "air": "sea"}},
        {"of": two, "camera": [{"name": "left", "turn": 30}, {"name": "right", "turn": -30}]}, {"of": ["SM_Jug"], "sizes": [32, 16], "size": 64}, {"of": ["SM_Jug_S01"]}, {"of": two, "exact": True}, {"of": two, "exact": True, "mood": "crypt"}, {"of": two, "denoise": False}, {"of": two, "tone": "agx", "bloom": .3},
        {"of": ["SM_Jug"], "sheet": {"turns": 4}, "size": 48}, {"of": ["SM_Jug"], "sheet": {"turns": [0, 90]}, "size": 48, "relief": True, "glow": True}, {"of": [], "effects": ["Fire"], "sheet": {"frames": 6}, "size": 48}, {"name": "Both"}, {"name": "Still"},
        {"of": ["SM_Lamp"], "video": {"seconds": .5, "fps": 8}, "camera": {"spin": 90}, "size": [64, 36]}, {"of": ["SM_Jug"], "video": {"seconds": 1, "fps": 6}, "size": [64, 36], "effects": [{"kind": "flame", "at": [.2, 0, 0]}]}, {"of": ["SM_Jug"], "video": {"seconds": .5, "fps": 6}, "size": [64, 36], "sky": {"kind": "fair", "air": "misty"}},
        {"of": ["SM_Jug"], "video": {"seconds": .5, "fps": 6}, "size": [64, 36], "smoke": {"from": [0, 0, .25], "kind": "torch", "size": .5}},
        # What goes to the processor, and why.
        {"of": two, "gpu": False}, {"of": two, "gpu": False, "sky": "fair"}]
    return [(t, a) for a in o]
CARD_RECIPES = [("home", ["SM_Kitchen", "SM_Radiator", "SM_Tap"]), ("textures", ["SM_Crate", "SM_Axe"]), ("sculpt", ["SM_Candles", "SM_Slab", "SM_Pot"]), ("modelling", ["SM_ChainLamp", "SM_RuneStone", "SM_Horn"]), ("physics", ["SM_Chandelier", "SM_Goblet"]), ("validate", ["SM_Jug"]), ("rooms", None),
    ("saint", None), ("brook", None), ("dawn", None), ("dusk", None), ("street", None), ("valley", None), ("wood", None)]
# Hair and skin: strips from afar, strands near by, as it moves, and each hair for itself, which no card draws.
SAINT = [{"of": "SK_Saint", "size": [96, 128]}, {"of": {"of": "SK_Saint", "clip": "Stand", "time": 1.6}, "shutter": .5, "light": "hero", "size": [96, 128]}, {"of": "SK_Saint", "camera": {"on": "head", "near": .4}, "size": [160, 120], "floor": "shadow"},
    {"of": "SK_Saint", "camera": {"on": "head", "near": .3}, "size": [160, 120], "meter": .5, "light": "studio"}, {"of": "SK_Saint", "camera": {"on": "head", "near": .4}, "size": [64, 48], "samples": 2, "exact": True}, {"of": "SK_Saint", "sheet": {"clip": "Stand", "frames": 3}, "size": 64}]
def faults():
    """What the kernel has told of the card since this began. None: it is not to be read."""
    r = subprocess.run(["journalctl", "-k", "--no-pager", "-o", "cat", "--since", "@%d" % int(BEGAN)], capture_output=True)
    return None if r.returncode else [l for l in r.stdout.decode(errors="replace").splitlines() if "NVRM" in l and "Xid" in l]
BEGAN = time.time()
def well():
    f = faults()
    if f is None: raise SystemExit("card: the kernel's words on the card cannot be read, so nothing more is asked of it")
    if f: raise SystemExit(f"card: STOPPED, the card has a fault: {f}")
def resident(pid): return int(re.search(r"VmRSS:\s+(\d+)", open(f"/proc/{pid}/status").read())[1]) >> 10
def card():
    """The pictures that the graphics card of this machine draws, one program after the other: ONLY=<text> of an ask; MANY=<n> times each; ROW=<n> of one in a row; RUST_THREADS=<n> for the Rust; CARD_RECIPES=1 (or some of their names) the repository's recipes, small."""
    things()
    well()
    only, many = os.environ.get("ONLY", ""), int(os.environ.get("MANY", 1))
    for s in sides:
        # The programs a driver made take a minute anew: each side's own are kept from one run to the next.
        s.kept = os.path.join(CRATE, "target/against/beside/programs-" + s.name)
        if os.path.isdir(s.kept): shutil.copytree(s.kept, s.top + "/cache/relay-art/gpu", dirs_exist_ok=True)
    env = {"RELAY_ART_GPU": "", "RELAY_ART_THREADS": "6", **({"VK_DRIVER_FILES": os.environ["VK_DRIVER_FILES"]} if "VK_DRIVER_FILES" in os.environ else {})}
    # dusk's land has four triangles more by the Rust on several threads than on one (a sum over them, world/land.rs): RUST_THREADS=1 for it.
    open_ = [s.serve("card.sock", **{**env, **({"RELAY_ART_THREADS": os.environ["RUST_THREADS"]} if s is sides[0] and "RUST_THREADS" in os.environ else {})}) for s in sides]
    if os.environ.get("CARD_RECIPES"):
        for s in sides: shutil.copytree(CRATE + "/recipes", s.root + "/recipes", dirs_exist_ok=True)
        asks = [(f"recipes/{r}.star", a) for r, of in CARD_RECIPES for a in ([{"of": [x], "size": [160, 120]} for x in of] if of else [{"name": n, "size": [192, 108], "draft": True} for n in {"rooms": ["Chairs", "Corner"], "saint": ["Mist"], "wood": ["floor"]}.get(r, [r])] + (SAINT if r == "saint" else []))
            if os.environ["CARD_RECIPES"] == "1" or r in os.environ["CARD_RECIPES"].split(",")]
    else: asks = card_asks()
    files = other = by_card = by_hand = steps = 0
    seen_ = [{}, {}]
    def one(i, q, line=None):
        s = sides[i]
        l = line or open_[i][2]
        l.s.settimeout(900)
        v = l.ask({"op": "render", "root": s.root, **q})
        if v is None: raise SystemExit(f"{s.name}: the daemon went away at {q}")
        j, out = json.loads(v), {}
        def walk(x):
            for y in x.values() if isinstance(x, dict) else x if isinstance(x, list) else []: walk(y)
            if isinstance(x, str) and "\n" not in x and len(x) < 300 and os.path.isfile(os.path.join(s.root, x)): out[x] = open(os.path.join(s.root, x), "rb").read()
        walk(j)
        return s.plain(v), j, out
    for path, a in asks:
        q = {"path": path, "size": [160, 96], "samples": 8, "seconds": 600, "fresh": True, **a}
        what = f"card: {path} {json.dumps(a)}"
        if not any(o in what for o in only.split("|")): continue
        said = [set(), set()]
        for _ in range(many):
            two = [one(i, q) for i in (0, 1)]
            for i in (0, 1): said[i].add(tuple(sorted((k, hashlib.sha256(b).hexdigest()[:8]) for k, b in two[i][2].items())))
            if "not in C yet" in two[1][0]: LATER[0] += 1; print(f"not in C yet: {what}"); break
            alike(what, two[0][0], two[1][0])
            if not two[0][1].get("ok", True): REFUSED.append(what); print(f"{what}: refused: {two[0][0][:300]}"); break
            for w in re.findall(r'"drawn_by":"([^"]*)"', two[0][0]):
                if w.startswith("graphics card"): by_card += 1
                else: by_hand += 1; print(f"{what[:110]}: {w}")
            for k in sorted(set(two[0][2]) | set(two[1][2])):
                x, y = two[0][2].get(k), two[1][2].get(k)
                files += 1
                if x == y: continue
                d = x and y and apart(x, y)
                # Only what hangs on a shadow's share or is the relief may be a step off, in a few places (PLAN.md, gpu).
                if d and d[1] <= 1 and d[0] * 100 <= d[2]: steps += 1; print(f"{what}: {k}: {d[0]} of {d[2]} numbers are one step apart")
                else: other += 1; bad.append(f"{what}: {k}: {d or 'other files'} (how many numbers, by how much at most, of how many)")
        if many > 1: print(f"{what}: {len(said[0])} answers of the Rust in {many}, {len(said[1])} of the C, {'the same' if said[0] == said[1] else 'NOT THE SAME'}")
        if os.environ.get("CARD_RECIPES"): time.sleep(7); print(f"{what[:120]}: held by the Rust {resident(open_[0][0].pid)} MB, by the C {resident(open_[1][0].pid)} MB")
        well()
    print(f"card: {by_card} answers of the card, {by_hand} of the processor; {files} files, {steps} of them a step apart in a few places, {other} otherwise")
    row = int(os.environ.get("ROW", 60))
    if "ROW" in os.environ or not only and not os.environ.get("CARD_RECIPES"):
        # What is kept, and for whom.
        k = {"path": "things.star", "of": ["SM_Lamp"], "size": [96, 64], "samples": 4, "name": "kept"}
        for how in ({}, {}, {"gpu": False}, {"gpu": False}, {}, {"fresh": True}, {}, {"gpu": True}):
            a, b = one(0, {**k, **how}), one(1, {**k, **how})
            alike(f"kept {how}", a[0], b[0])
        # Many in a row, and nothing more is held for it.
        for i, s in enumerate(sides):
            m = {"path": "things.star", "of": ["SM_Jug", "SM_Lamp"], "size": [160, 96], "samples": 8, "seconds": 600, "fresh": True, "mood": "crypt"}
            for _ in range(15): was = one(i, m)
            others = {}
            a = resident(open_[i][0].pid)
            for n in range(row):
                if n and n % 60 == 0: print(f"{s.name}: {resident(open_[i][0].pid)} MB after {15 + n}")
                now = one(i, m)
                for k in was[2]:
                    if now[2].get(k) == was[2][k]: continue
                    d = apart(was[2][k], now[2].get(k, b""))
                    others.setdefault((k, d), []).append(n)
                    if not d or d[1] > 1 or d[0] * 100 > d[2]: bad.append(f"{s.name}: picture {n} of many in a row is another: {k}: {d}")
            for (k, d), at in others.items(): print(f"{s.name}: {k} of many in a row: {d} (how many numbers, by how much at most, of how many) in {len(at)} of {row}")
            b = resident(open_[i][0].pid)
            print(f"{s.name}: {a} MB after 15 pictures, {b} MB after {15 + row}")
            time.sleep(7)
            print(f"{s.name}: {resident(open_[i][0].pid)} MB when it was left alone for a while")
            alike(f"{s.name}: holds no more after many", True, b <= a + 40)
            # Two at once, over one card.
            xs = [Line(open_[i][1]) for _ in range(2)]
            for x in xs: x.s.settimeout(300)
            for n, x in enumerate(xs): x.put(json.dumps({"op": "render", "root": s.root, **m, "out": f"two{n}.png"}).encode() + b"\n")
            alike(f"{s.name}: two at once", [True, True], ['"drawn_by":"graphics card"' in x.get() for x in xs])
            alike(f"{s.name}: two at once are the picture they are alone", [was[2][was[1]["path"]]] * 2, [open(f"{s.root}/two{n}.png", "rb").read() for n in range(2)])
            # One goes away in the middle of a long one; the next has its picture.
            x = Line(open_[i][1])
            x.put(json.dumps({"op": "render", "root": s.root, **m, "samples": 4096, "noise": 1e-6, "size": [640, 360], "out": "long.png"}).encode() + b"\n")
            time.sleep(1.5)
            v = json.loads(open_[i][2].ask({"op": "stats"}))
            alike(f"{s.name}: it is at it", 1, len(v["calls"]))
            x.close()
            t = time.time()
            now = one(i, m)
            alike(f"{s.name}: the next is as ever", was[2], now[2])
            for _ in range(200):
                if not json.loads(open_[i][2].ask({"op": "stats"}))["calls"]: break
                time.sleep(.05)
            alike(f"{s.name}: nobody works for who is gone", ([], False), (json.loads(open_[i][2].ask({"op": "stats"}))["calls"], os.path.exists(s.root + "/long.png")))
            print(f"{s.name}: a picture after one that nobody waits for: {time.time() - t:.1f} s")
        well()
    # Told to end in the middle of a picture.
    out = []
    for i, s in enumerate(sides):
        p, path, l = open_[i]
        x = Line(path)
        x.put(json.dumps({"op": "render", "root": s.root, "path": "things.star", "of": ["SM_Jug"], "samples": 4096, "noise": 1e-6, "size": [640, 360], "fresh": True, "id": 7}).encode() + b"\n")
        time.sleep(1.5)
        a = json.loads(l.ask({"op": "shutdown", "force": True, "root": s.root, "id": 5}))
        out.append([a["stopping"], [c["call"] for c in a["left"]], a["card"], s.plain(x.get() or "nothing"), p.wait(30), os.path.exists(path)])
        if os.path.isdir(s.top + "/cache/relay-art/gpu"): shutil.rmtree(s.kept, ignore_errors=True); shutil.copytree(s.top + "/cache/relay-art/gpu", s.kept)
    print(f"card: at the end it is {out[0][2]!r}, {out[1][2]!r}")
    alike("card: told to end in the middle of a picture", *out)
    well()

try:
    for w in WHICH:
        t, n = time.time(), len(told)
        NOW.clear(); GROUP[0] = w
        globals()[w]()
        for x in sides: x.exact = False          # films and moved are held to the stopwatch words too; the next group is not
        if KEEPS == "write":
            KEPT[w] = list(NOW)
            with open(KEPT_AT + ".new", "w") as f: f.write("{\n" + ",\n".join(f"{json.dumps(k)}: [\n" + ",\n".join(json.dumps(x, ensure_ascii=False) for x in v) + "\n]" for k, v in sorted(KEPT.items())) + "\n}\n")
            os.replace(KEPT_AT + ".new", KEPT_AT)
        if KEEPS == "hold" and len(NOW) != len(KEPT.get(w, [])): bad.append(f"{w}: {len(NOW)} told now, {len(KEPT.get(w, []))} then")
        print(f"{w}: {len(told) - n} held side by side, {time.time() - t:.0f} s; so far {SAID[0]} answered and {len(REFUSED)} refused alike", flush=True)
        # Read these: what was meant to be answered and is not compares nothing but a mistake's words.
        print("refused:\n  " + "\n  ".join(w[:150] for w in REFUSED)); REFUSED.clear()
finally:
    for s in sides:
        for p in s.daemons:
            if p.poll() is None: p.kill(); p.wait()
        # One a call started by itself is told to go, by its own socket.
        for f in os.listdir(s.top + "/run"):
            try: x = Line(s.top + "/run/" + f); x.ask({"op": "shutdown", "force": True}); x.close()
            except OSError: pass
    time.sleep(.2)
    shutil.rmtree(top, ignore_errors=True)
if bad and os.environ.get("THREADS") != "1": print("Before a mistake is looked for in the C: once more with THREADS=1. The Rust has sums of floats cut among its threads (c/PLAN.md, Left to chance).")
print(f"{len(told)} held side by side, {LATER[0]} not in C yet, {len(bad)} unlike")
for b in bad[:int(os.environ.get("SAY", 12))]: print(b)
sys.exit(bool(bad or LATER[0]))
