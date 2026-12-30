#!/usr/bin/env python3
"""faults.py <program> [disk|short|memory|spoilt ..] [part=<i>/<n>] [secs=<seconds>] [most=<places a story>]: what the tool does when the machine goes wrong under it.

<program>: the whole tool with fuzz/test_faults.c linked in, under the checkers (fuzz/faults.sh builds it). Each story is a worktree, some calls before and
one that is tried. It is asked once well, which says what files it leaves and how many places it passes where a file is changed or memory asked for; then
once for each of those places:
  disk    the disk is full from there on; that one call fails; the process is killed there. (Every place.)
  short   reads and writes do a part at a time and are interrupted: the same files, to the byte. (Many seeds.)
  memory  there is none left at that ask, or from there on. (Places drawn by dice: there are hundreds of thousands.)
  spoilt  each file on the shelf cut short, emptied, changed by a bit, made a folder, not to be read: the same files, to the byte.
Always wanted: an answer in JSON, `ok` or a reason; not a word of the checkers; each file old or new and whole and nothing left beside them; after an export
that was refused all files as they were, or it says that some are in; and asked again with the machine well, the files of a run that never was disturbed, with nothing left over. Ends 1 if not so."""
import collections, hashlib, json, os, random, re, shutil, struct, subprocess, sys, tempfile, time

program = os.path.abspath(sys.argv[1])
words = sys.argv[2:]
said = dict(w.split("=", 1) for w in words if "=" in w)
which = [w for w in words if "=" not in w] or ["disk", "short", "memory", "spoilt"]
part, parts = map(int, said.get("part", "0/1").split("/"))
secs, only = float(said.get("secs", 0)), said.get("story")
here = os.path.dirname(os.path.abspath(__file__))
top = tempfile.mkdtemp(prefix="art-faults-")
rng = random.Random(int(said.get("seed", 7)) * 1000 + part)

CRATE = '''a = Asset("SM_Crate")
a.box((.6, .4, .3), (0, 0, .15), "Oak")
a.add(solid.box((.2, .2, .1), at=(0, 0, .35)).bevel(.01), "Steel")
a.texture(size=64, mats={"Oak": [tex.like("oak")], "Steel": [tex.like("steel")]})
a.done()
b = Asset("SM_Pole")
b.lathe([(0, 0), (.02, 0), (.02, .3), (0, .3)], "Steel")
b.done()
'''
OLDER = CRATE + 'c = Asset("SM_Gone")\nc.box((.1, .1, .1), (0, 0, .05), "Oak")\nc.done()\n'
SETS = {"must": ["a round top"], "size": [.6, .4, .3], "tris": 4000}
# name: (the files, the calls before, the call that is tried)
STORIES = {
    "build": ({"crate.star": CRATE}, [], ["build", "crate.star"]),
    "export": ({"crate.star": CRATE}, [], ["export", "crate.star", "out"]),
    "export over": ({"crate.star": CRATE, "older.star": OLDER}, [["cp", "older.star", "crate.star"], ["export", "crate.star", "out"], ["cp", "new.star", "crate.star"]], ["export", "crate.star", "out"]),
    "godot over": ({"crate.star": CRATE, "older.star": OLDER}, [["cp", "older.star", "crate.star"], ["export", "crate.star", "game", "--godot"], ["cp", "new.star", "crate.star"]], ["export", "crate.star", "game", "--godot"]),
    "web over": ({"crate.star": CRATE, "older.star": OLDER}, [["cp", "older.star", "crate.star"], ["export", "crate.star", "site", "--web"], ["cp", "new.star", "crate.star"]], ["export", "crate.star", "site", "--web"]),
    "web one": ({"crate.star": CRATE}, [["export", "crate.star", "site", "--web", "together=Set"]], ["export", "crate.star", "site", "--web", "together=Set", "side=128"]),
    "any": ({"crate.star": CRATE}, [], ["export", "crate.star", "out", "--any"]),
    "accept": ({"crate.star": CRATE.replace("(0, 0, .35)", "(0, 0, .9)")}, [], ["export", "crate.star", "out", "--accept", json.dumps([{"check": "loose", "of": "SM_Crate", "why": "the lid hangs over it as it was drawn"}, {"check": "float", "of": "SM_Crate", "why": "the lid hangs over it as it was drawn"}])]),
    "brief": ({"crate.star": CRATE}, [["brief", "crate.star", json.dumps({"asset": "SM_Pole", "set": {"must": ["a foot"]}})]], ["brief", "crate.star", json.dumps({"asset": "SM_Crate", "set": SETS})]),
    "snap": ({"crate.star": CRATE}, [["snap", "crate.star", "label=one"]], ["snap", "crate.star", "label=two"]),
    "render": ({"crate.star": CRATE}, [], ["render", "crate.star", json.dumps({"of": ["SM_Crate"], "size": 24, "samples": 1, "out": "a.png"})]),
    "match": ({"crate.star": CRATE}, [["render", "crate.star", json.dumps({"of": ["SM_Pole"], "size": 32, "samples": 1, "out": "ref.png"})]], ["match", "crate.star", json.dumps({"asset": "SM_Pole", "reference": "ref.png"})]),
    "show": ({"crate.star": CRATE}, [["show", "crate.star", json.dumps({"title": "one"})]], ["show", "crate.star", json.dumps({"title": "two", "pins": [{"at": [0, 0, 1], "text": "x"}]})]),
    "convert": ({"crate.star": CRATE, "crate.glb": None}, [], ["convert", "crate.glb", "small.glb", "small=prop"]),
    "view": ({"crate.star": CRATE}, [], ["view", "crate.star", "SM_Crate", "size=32"]),
}
LEFT = re.compile(r"\.tmp\d|\.tmp$|\.part-|/\.going\.json$|/\.film-")
BAD = re.compile(r"AddressSanitizer|LeakSanitizer|MemorySanitizer|ThreadSanitizer|runtime error|place \d+ of a list|signal (4|7|8|11)\b|Segmentation|another memory than")


def env_of(root, **more):
    e = {k: v for k, v in os.environ.items() if not k.startswith(("RELAY_", "XDG_"))}
    e.update(XDG_CACHE_HOME=root + ".cache", XDG_RUNTIME_DIR=root + ".run", RELAY_ART_GPU="0", RELAY_ART_FULL="1", RELAY_ART_THREADS="2", HOME=root + ".cache",
             ASAN_OPTIONS="allocator_may_return_null=1:detect_leaks=0:handle_abort=0:abort_on_error=0", **more)
    return e


def ask(root, call, fault=None, long_=300):
    if call[0] == "cp":
        shutil.copy(os.path.join(root, call[1]), os.path.join(root, call[2]))
        return None
    more = {}
    if fault:
        more = {"RELAY_FAULT": fault, "RELAY_FAULT_COUNT": root + ".count", "RELAY_FAULT_SAID": root + ".said"}
        for f in (root + ".count", root + ".said"):
            if os.path.exists(f): os.unlink(f)
    os.makedirs(root + ".run", exist_ok=True)
    try: r = subprocess.run([program, "--local", *call], cwd=root, env=env_of(root, **more), stdin=subprocess.DEVNULL, capture_output=True, timeout=long_)
    except subprocess.TimeoutExpired: return ("hang", None, "")
    try: a = json.loads(r.stdout)
    except ValueError: a = None
    return (r.returncode, a, r.stderr.decode(errors="replace"))


def files(root):
    out = {}
    for d, _, names in os.walk(root):
        for n in names:
            p = os.path.join(d, n)
            with open(p, "rb") as f: out[os.path.relpath(p, root)] = f.read()
    return out


def counted(root):
    with open(root + ".count", "rb") as f: return struct.unpack("<3Q", f.read(24))


class Story:
    def __init__(self, name):
        self.name, (self.given, self.before, self.call) = name, STORIES[name]
        self.n = 0
        self.base = os.path.join(top, re.sub(r"\W", "_", name))
        self.fresh(self.base)
        for c in self.before:
            r = ask(self.base, c)
            if r and (r[0] or not r[1] or not r[1].get("ok")): sys.exit(f"{name}: what goes before is not well: {c} {r}")
        self.was = files(self.base)
        two = []
        for i in range(2):
            w = self.copy()
            r = ask(w, self.call, "none:0")
            if r[0] not in (0, 1) or not r[1] or not r[1].get("ok"): sys.exit(f"{name}: it is not well when nothing fails: {r}")
            self.many = counted(w)
            two.append(files(w))
            if not i: self.shelf = w + ".cache"; self.kept = w
            else: self.gone(w)
        # What says when it was made is not held to its bytes.
        self.odd = {f for f in two[0] if two[0][f] != two[1].get(f)}
        self.well = two[0]
        if set(two[0]) != set(two[1]): sys.exit(f"{name}: two runs leave other files: {set(two[0]) ^ set(two[1])}")

    def fresh(self, w):
        os.makedirs(w)
        for f, t in self.given.items():
            if t is None: shutil.copy(os.path.join(here, "../../tests/whole/crate.glb"), os.path.join(w, f))
            else:
                with open(os.path.join(w, f), "w") as o: o.write(t)
        if "older.star" in self.given: shutil.copy(os.path.join(w, "crate.star"), os.path.join(w, "new.star"))

    def copy(self, shelf=None):
        self.n += 1
        w = f"{self.base}-{self.n}"
        shutil.copytree(self.base, w)
        if shelf: shutil.copytree(shelf, w + ".cache", symlinks=True)
        elif os.path.isdir(self.base + ".cache"): shutil.copytree(self.base + ".cache", w + ".cache")
        return w

    def gone(self, w):
        for x in (w, w + ".cache", w + ".run"): shutil.rmtree(x, ignore_errors=True)
        for x in (w + ".count", w + ".said"):
            if os.path.exists(x): os.unlink(x)

    def same(self, a, b, all_=True):
        """What differs between two sets of files, but for what says when."""
        return sorted(f for f in set(a) | set(b) if f not in self.odd and a.get(f) != b.get(f))


found = collections.OrderedDict()
tried = collections.Counter()


def tell(story, fault, what, root):
    where = open(root + ".said").readline().strip().replace(root, "") if os.path.exists(root + ".said") else ""
    where = re.sub(r"\d{3,}", "N", where)
    key = (story.name, fault.split(":")[0], what[:90], where)
    if key not in found:
        found[key] = [0, fault]
        print(f"FOUND {story.name} | {fault} at {where} | {what}", flush=True)
    found[key][0] += 1


def after(story, w, fault, r, whole=False):
    """What has to hold after a call that something went wrong under. `whole`: it had to come out as if nothing had."""
    tried[fault.split(":")[0]] += 1
    code, a, err = r
    texts = err
    d = w + ".cache/relay-art/stopped"
    for x, _, names in os.walk(w + ".cache"):
        if os.path.basename(x) == "stopped":
            for n in names:
                if n.endswith(".txt"):
                    with open(os.path.join(x, n), errors="replace") as f: texts += f.read()
    if code == "hang": tell(story, fault, "it does not come back", w); return
    if m := BAD.search(texts): tell(story, fault, "a memory fault or the like: " + texts[max(0, m.start() - 60):m.end() + 240].replace("\n", " / "), w)
    kind = fault.split(":")[0]
    main_killed = kind == "kill" and code == -9
    main_none = kind in ("mem", "memout") and code == -6 and "out of memory" in err
    if a is None:
        if not main_killed and not main_none and not (kind in ("mem", "memout", "fds", "full", "one") and code == 1 and err.strip()): tell(story, fault, f"no answer in JSON, ended {code}: {err[-200:]!r}", w)
    elif not a.get("ok") and not ((a.get("error") or {}).get("message") or "").strip(): tell(story, fault, f"refused without a reason: {json.dumps(a)[:200]}", w)
    # Memory that ran out ends the process at work by its own word; nothing else may.
    if a and "stopped" in a and not (kind == "kill" and a["stopped"] == 9) and not (kind in ("mem", "memout") and a["stopped"] == 6 and re.search(r"out of memory|no (memory left|lock|thread|process|room)", texts)): tell(story, fault, f"it stopped: {(a.get('error') or {}).get('message', '')[:400]}", w)
    ok = bool(a and a.get("ok"))
    now = files(w)
    left = [f for f in now if LEFT.search(f)]
    if whole and not ok: tell(story, fault, f"it should have come out: {json.dumps(a)[:300]}", w)
    if ok:
        diff = story.same(now, story.well)
        # What could not be taken away goes with the next one, which is looked at below.
        if kind == "one" and os.path.exists(w + ".said") and open(w + ".said").read().startswith("unlink"): diff = [f for f in diff if f in now and f in story.well and now[f] != story.well[f]]
        if diff: tell(story, fault, f"ok, and other files than undisturbed: {diff[:4]}", w)
    elif kind != "kill":
        if left: tell(story, fault, f"refused, and left beside: {[re.sub(chr(92) + 'd+', 'N', x) for x in left][:3]}", w)
        half = [f for f in now if f not in left and now[f] != story.was.get(f) and now[f] != story.well.get(f) and f not in story.odd]
        if half: tell(story, fault, f"refused, and a file neither old nor new: {half[:3]}", w)
        moved = [f for f in now if f not in left and now[f] != story.was.get(f)] + [f for f in story.was if f not in now]
        why = ((a or {}).get("error") or {}).get("message") or ""
        if story.call[0] == "export" and a and moved and not a.get("stopped") and "new files are in" not in why: tell(story, fault, f"refused, and changed: {sorted(moved)[:4]}", w)
    else:
        half = [f for f in now if f not in left and now[f] != story.was.get(f) and now[f] != story.well.get(f) and f not in story.odd]
        if half: tell(story, fault, f"ended, and a file neither old nor new: {half[:3]}", w)
    # And then all is well again.
    r = ask(w, story.call, "none:0")
    if r[0] == "hang" or not r[1] or not r[1].get("ok"): tell(story, fault, f"not well afterwards: {str(r)[:300]}", w); return
    now = files(w)
    if left := [f for f in now if LEFT.search(f)]: tell(story, fault, f"still left over after the next: {[re.sub(chr(92) + 'd+', 'N', x) for x in left][:3]}", w)
    if diff := [f for f in story.same(now, story.well) if not LEFT.search(f)]: tell(story, fault, f"other files afterwards: {diff[:4]}", w)


def turns(l):
    """Its share of them; of more than `most` a draw that is the same for every part."""
    l = list(l)
    if (most := int(said.get("most", 0))) and len(l) > most: l = [l[i] for i in sorted(random.Random(len(l)).sample(range(len(l)), most))]
    return [x for i, x in enumerate(l) if i % parts == part]


def disk(story):
    n, _, opened = story.many
    todo = [f"{k}:{i}" for k in ("full", "one", "kill") for i in range(1, n + 3)] + [f"fds:{i}" for i in range(1, opened + 3)]
    for fault in turns(todo):
        w = story.copy()
        after(story, w, fault, ask(w, story.call, fault))
        story.gone(w)


def short(story):
    for i in turns(range(1, int(said.get("seeds", 24)) + 1)):
        w = story.copy()
        after(story, w, f"short:{i}", ask(w, story.call, f"short:{i}"), True)
        story.gone(w)


def memory(story):
    n, end = story.many[1], time.time() + (secs or 60) / len(stories)
    # The first ones each, for that is where a program sets itself up; the rest by dice, as many small as large.
    todo = iter(turns([f"mem:{i}" for i in range(1, 41)]))
    while time.time() < end:
        fault = next(todo, None) or f"{rng.choice(('mem', 'mem', 'memout'))}:{int(n ** rng.random()) if rng.random() < .3 else rng.randrange(1, n + 1)}"
        w = story.copy()
        after(story, w, fault, ask(w, story.call, fault))
        story.gone(w)


def spoilt(story):
    if not os.path.isdir(story.shelf): return
    shelf = []
    for d, _, names in os.walk(story.shelf): shelf += [os.path.relpath(os.path.join(d, n), story.shelf) for n in names]
    ways = {
        "cut": lambda p, b: open(p, "wb").write(b[:len(b) // 2]), "cut by one": lambda p, b: open(p, "wb").write(b[:-1]), "empty": lambda p, b: open(p, "wb").close(),
        "a bit": lambda p, b: open(p, "wb").write(b[:(k := len(b) // 3)] + bytes([b[k] ^ 4]) + b[k + 1:]), "longer": lambda p, b: open(p, "wb").write(b + b"x"),
        "zeroes": lambda p, b: open(p, "wb").write(bytes(len(b))), "a folder": lambda p, b: (os.unlink(p), os.mkdir(p)), "a pipe": lambda p, b: (os.unlink(p), os.mkfifo(p)),
        "a loop": lambda p, b: (os.unlink(p), os.symlink(p, p)), "another": lambda p, b: open(p, "wb").write(open(os.path.join(story.shelf, shelf[0]), "rb").read())}
    todo = [(f, w) for f in sorted(shelf) for w in ways] + [(None, w) for w in ways]
    for f, way in turns(todo):
        w = story.copy(story.shelf)
        for x in ([f] if f else shelf):
            p = os.path.join(w + ".cache", x)
            with open(p, "rb") as g: b = g.read()
            if b or way not in ("a bit", "cut by one"): ways[way](p, b)
        after(story, w, f"spoilt:{way} {re.sub(r'[0-9a-f]{12,}', 'N', f or 'all')}", ask(w, story.call), True)
        story.gone(w)


try:
    stories = [Story(n) for n in STORIES if not only or n in only.split(",")]
    for s in stories: print(f"{s.name}: {s.many[0]} places where a file is changed, {s.many[1]} asks for memory, {s.many[2]} files opened", flush=True)
    for w in which:
        for s in stories: {"disk": disk, "short": short, "memory": memory, "spoilt": spoilt}[w](s)
    for k, (n, f) in found.items(): print(f"{n:5} x {k[0]} | first {f} | {k[2]} | {k[3]}")
    print(f"faults: {sum(tried.values())} tried ({', '.join(f'{n} {k}' for k, n in sorted(tried.items()))}), {len(found)} kinds found")
    sys.exit(bool(found))
finally: shutil.rmtree(top, ignore_errors=True)
