#!/usr/bin/env python3
"""vary.py <program> <seconds> [seed=1] [at=1] [wait=150] [as=]: whole recipes, changed by dice, through the program itself.

What fuzz_make.c has no time for (a person, a beast, a car, a room, a simulation, a film) is made here from every recipe the folder has: numbers turned to
others, a word put for another that stands at the same argument elsewhere, calls left out, doubled and taken from another recipe. Then one asset of it is
built, looked at, rendered, filmed, reviewed or exported, as a call has it. Wanted is an answer: a model or a reason, and not a word of the checkers.
What did not hold is kept in target/fuzz/vary/<seed>-<n>/: its recipe and `ask`. `at`: so many side by side, each with a seed of its own. `as=whole`: nothing
is changed, each recipe is made once for each way of asking. Ends 1 if anything was found."""
import collections, glob, json, os, random, re, shutil, signal, subprocess, sys, tempfile, time

program = os.path.abspath(sys.argv[1])
over = dict(a.split("=", 1) for a in sys.argv[3:])
seed, wait, whole = int(over.get("seed", 1)), float(over.get("wait", 150)), over.get("as") == "whole"
here = os.path.dirname(os.path.abspath(__file__))
kept = os.path.join(here, "../../target/fuzz/vary")
at = int(over.get("at", 1))
if at > 1:
    run = [subprocess.Popen([sys.executable, "-I", __file__, program, sys.argv[2], *[a for a in sys.argv[3:] if not a.startswith(("seed=", "at="))], f"seed={seed + i}", f"part={i}/{at}"]) for i in range(at)]
    sys.exit(max(r.wait() for r in run))
end = time.time() + float(sys.argv[2])
dice = random.Random(seed)
BAD = re.compile(r"(AddressSanitizer|ThreadSanitizer|MemorySanitizer|runtime error|place \d+ of a list|another memory than|not so:|SUMMARY).*")

OF = {}
for p in sorted(sum((glob.glob(os.path.join(here, g)) for g in ("../../recipes/*.star", "../../tests/*/*.star", "../cloud/*/*.star", "../cloud/*/recipes/*.star", "../goods/*.star")), [])):
    with open(p, encoding="utf-8", errors="replace") as f: OF[os.path.relpath(p, here)] = f.read()
NUMBER = re.compile(r"(?<![\w.\"'#])-?(?:\d+\.?\d*|\.\d+)(?![\w\"'])")
WORD = re.compile(r'"(?:[^"\\\n]|\\.)*"')
NAMED = re.compile(r'\b([a-z_]\w*)=("(?:[^"\\\n]|\\.)*"|-?(?:\d+\.?\d*|\.\d+)|True|False|None|\((?:[^()"\n]){0,60}\)|\[(?:[^\[\]"\n]){0,60}\])')
MADE = re.compile(r'\b(?:Asset|Figure|Level|Picture|Material)\(\s*"([^"]+)"')
BEGINS = re.compile(r"\.([a-z_]\w*)\(")


def close(t, i):
    """The place after the bracket that ends what begins at `i`."""
    deep, k = 0, i
    while k < len(t):
        c = t[k]
        if c == '"':
            m = WORD.match(t, k)
            if not m: return None
            k = m.end(); continue
        if c == "#": k = t.find("\n", k); k = len(t) if k < 0 else k; continue
        if c in "([{": deep += 1
        elif c in ")]}":
            deep -= 1
            if not deep: return k + 1
        k += 1
    return None


values, links, follows = collections.defaultdict(set), collections.defaultdict(set), collections.defaultdict(set)
for t in OF.values():
    for m in NAMED.finditer(t): values[m[1]].add(m[2])
    for m in BEGINS.finditer(t):
        e = close(t, m.end() - 1)
        if e and e - m.start() < 400: links[m[1]].add(t[m.start():e])
        if e and (n := BEGINS.match(t, e)) and (z := close(t, n.end() - 1)) and z - e < 400: follows[m[1]].add(t[e:z])
values = {k: sorted(v) for k, v in values.items()}
links = {k: sorted(v) for k, v in links.items()}
follows = {k: sorted(v) for k, v in follows.items()}


def number(x):
    v = float(x)
    k = dice.randrange(10)
    if k == 0: v = 0.
    elif k == 1: v = -v
    elif k == 2: v *= 10
    elif k == 3: v /= 10
    elif k == 4: v = dice.choice([1e-6, 1e6, 1e9, -1e9, 1e38, 1e300, .5, 1, 2, 3, 7, 360, 4096, 65536, 2147483648])
    elif k == 5: v += dice.choice([-1, 1])
    else: v *= dice.uniform(.3, 2.5)
    return str(int(v)) if "." not in x and abs(v) < 1e18 else repr(v)


def changed(t):
    for _ in range(dice.choice([1, 1, 1, 1, 2, 2, 3, 5])):
        k = dice.randrange(12)
        if k < 4 and (l := list(NUMBER.finditer(t))):
            m = dice.choice(l)
            t = t[:m.start()] + number(m[0]) + t[m.end():]
        elif k < 8 and (l := list(NAMED.finditer(t))):
            m = dice.choice(l)
            t = t[:m.start(2)] + dice.choice(values.get(m[1], [m[2]])) + t[m.end(2):]
        elif l := [(m, e) for m in BEGINS.finditer(t) if (e := close(t, m.end() - 1)) and e - m.start() < 1200]:
            m, e = dice.choice(l)
            if k == 8: t = t[:m.start()] + t[e:]                                              # left out
            elif k == 9: t = t[:e] + t[m.start():e] + t[e:]                                   # twice
            elif k == 10: t = t[:m.start()] + dice.choice(links.get(m[1], [t[m.start():e]])) + t[e:]      # the same one of another recipe
            elif m[1] in follows: t = t[:e] + dice.choice(follows[m[1]]) + t[e:]              # what comes after such a one elsewhere
    return t


def small(t):
    """Its pictures small, which is most of the time a model takes; one in eight is left as it is."""
    if dice.random() < .125: return t
    at = 0
    while m := re.compile(r"\.texture\(").search(t, at):
        e, at = close(t, m.end() - 1), m.end()
        if not e: break
        x = re.sub(r"\bsize=\d+", "size=128", t[m.start():e])
        if "size=" not in x: x = x[:-1] + ", size=128)"
        t = t[:m.start()] + x + t[e:]
    return t


def asks(which):
    one = [which] if which else []
    only = {"asset": which} if which else {}
    j = lambda **k: json.dumps({**only, **k})
    return [["build", "r.star", *one]] * 3 + [["review", "r.star", j()], ["check", "r.star"], ["query", "r.star", json.dumps(dice.choice([{"layout": True}, {"walk": True}, *([{k: which} for k in ("bbox", "physics", "texels", "parts", "sizes", "sym", "kit")] + [{"clearance": [which, which]}, {"section": [which, .3]}, {"ray": {"from": [3, 3, 1], "dir": [-1, -1, -.2]}}, {"at": [0, 0, .5]}, {"height": [0, 0]}] if which else [])]))],
            ["view", "r.star", *(one or ["SM_X"]), "--size", "64"], ["view", "r.star", *(one or ["SM_X"]), "--overlay", dice.choice(["materials", "wear", "dirt", "parts", "uv", "maps", "textured", "clay"]), "--size", "64"],
            ["render", "r.star", json.dumps({**({"of": one} if one else {}), "size": 48, "samples": 2})], ["film", "r.star", json.dumps({"size": 48, **({"figure": which} if which and which[:2] == "SK" else {})})], ["rig", "r.star", json.dumps({"figure": which} if which and which[:2] == "SK" else {})],
            ["export", "r.star", "out", *one], ["export", "r.star", "out", *one, "--godot"], ["export", "r.star", "out", *one, "--web"], ["convert", "r.star", "x.glb"],
            ["show", "r.star", "{}"], ["snap", "r.star", "{}"]]


top = tempfile.mkdtemp(prefix="art-vary-")
env = {k: v for k, v in os.environ.items() if not k.startswith(("RELAY_", "XDG_"))}
env.update(RELAY_ART_GPU="0", RELAY_ART_THREADS=over.get("threads", "2"), RELAY_ART_FULL="1", RELAY_ART_SOCKET=top + "/none", XDG_CACHE_HOME=top + "/cache", XDG_RUNTIME_DIR=top, HOME=top,
           ASAN_OPTIONS="detect_leaks=0:handle_abort=0:allocator_may_return_null=1", TSAN_OPTIONS="halt_on_error=1:report_signal_unsafe=0", **({"LLVM_PROFILE_FILE": over["profile"]} if "profile" in over else {}))
found, done, slow = {}, collections.Counter(), []
root = top + "/w"
first = time.time()
part, parts = map(int, over.get("part", "0/1").split("/"))
every = [(p, a) for p in OF for a in range(len(asks("x")))][part::parts] if whole else None
n = 0
while time.time() < end and (not whole or every):
    n += 1
    if whole:
        i = dice.randrange(len(every))
        p, k = every.pop(i)
        t = small(OF[p])
    else:
        p = dice.choice(list(OF))
        t = changed(small(OF[p]))
    shutil.rmtree(root, ignore_errors=True)
    if n % 40 == 0: shutil.rmtree(top + "/cache", ignore_errors=True)
    os.makedirs(root)
    for f in glob.glob(os.path.join(os.path.dirname(os.path.join(here, p)), "*")):
        if os.path.isfile(f) and not f.endswith(".star") and os.path.getsize(f) < 4 << 20: shutil.copy(f, root)
    with open(root + "/r.star", "w") as o: o.write(t)
    made = [x for x in MADE.findall(t) if "%" not in x]
    which = dice.choice(made) if made and dice.random() < .85 else None
    l = asks(which)
    q = l[k] if whole else dice.choice(l)
    began = time.time()
    r = subprocess.Popen([program, "--local", *q], cwd=root, env=env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE, start_new_session=True)
    try: out, err = r.communicate(timeout=wait)
    except subprocess.TimeoutExpired:
        # Slow under the checkers is no fault; it is told, to be looked at with the program itself.
        os.killpg(r.pid, signal.SIGKILL)
        out, err = r.communicate()
        done["not done in time"] += 1
        m = BAD.search(err.decode(errors="replace"))
        if not m:
            slow.append(p)
            if "keep_slow" in over: os.makedirs(kept, exist_ok=True); shutil.copy(root + "/r.star", f"{kept}/slow-{seed}-{n}.star"); open(f"{kept}/slow-{seed}-{n}.ask", "w").write(json.dumps(q))
            continue
    texts = err.decode(errors="replace")
    for x, _, fs in os.walk(top + "/cache"):
        if os.path.basename(x) == "stopped":
            for f in fs:
                if f.endswith(".txt"):
                    with open(os.path.join(x, f), errors="replace") as h: texts += h.read()
                    os.unlink(os.path.join(x, f))
    try: a = json.loads(out)
    except ValueError: a = None
    what = None
    if m := BAD.search(texts): what = m[0][:300]
    elif a is None: what = f"no answer in JSON, ended {r.returncode}: {texts[-300:]!r}" if r.returncode != -9 else None
    elif "stopped" in a: what = f"it stopped: {(a.get('error') or {}).get('message', '')[:400]}" if a["stopped"] != 9 else None
    elif not a.get("ok") and not a.get("findings") and not (a["error"] if isinstance(a.get("error"), str) else (a.get("error") or {}).get("message") or "").strip(): what = "refused without a reason"
    done[("" if a and a.get("ok") else "refused " if a else "ended ") + q[0]] += 1
    if "say" in over: print(f"{time.time() - began:5.1f} s {p[-22:]} {' '.join(q)[:60]} | {json.dumps(a)[:260] if a and not a.get('ok') else 'ok' if a else r.returncode}", flush=True)
    if what:
        key = re.sub(r"0x[0-9a-f]+|\d+", "N", what)[:120]
        if key not in found:
            to = f"{kept}/{seed}-{n}"
            shutil.rmtree(to, ignore_errors=True); shutil.copytree(root, to)
            with open(to + "/ask", "w") as o: o.write(json.dumps(q))
            with open(to + "/said", "w") as o: o.write(texts)
            print(f"FOUND {p} {' '.join(q)} | {what} | kept in {os.path.relpath(to)}", flush=True)
        found[key] = found.get(key, 0) + 1
shutil.rmtree(top, ignore_errors=True)
print(f"vary, seed {seed}: {n} asks in {time.time() - first:.0f} s ({', '.join(f'{v} {k}' for k, v in sorted(done.items()))}); {len(found)} different finds" + (f"; slow: {', '.join(sorted(set(slow)))[:600]}" if slow else ""))
sys.exit(1 if found else 0)
