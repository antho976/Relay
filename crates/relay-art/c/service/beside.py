# beside.py <the Rust's program> <the C's> <relay-art's folder> [words|lines|mcp|ends|stop ..]: beside.sh says what this is. Every program that is
# started here gets a home, a cache and a socket in a folder made with mkdtemp, and is ended by its own number.
import json, os, random, re, shutil, signal, socket, stat, subprocess, sys, tempfile, time

RUST, C, CRATE = sys.argv[1:4]
WHICH = sys.argv[4:] or ["words", "lines", "mcp", "ends", "stop"]
top = os.path.realpath(tempfile.mkdtemp(prefix="art-beside-"))
CRATE_STAR = '''a = Asset("SM_Crate")
a.box((0.6, 0.4, 0.04), (0, 0, 0.02), "Oak")
a.box((0.1, 0.02, 0.1), (0, -0.21, 0.2), "Gold")
a.done()
'''
FAILS = 'c = Asset("SM_Open")\nc.tube([(0, 0, 0), (0, 0, .2)], .01, "Steel", cap = False)\nc.done()\nd = Asset("Lamp")\nd.lathe([(0, 0), (.02, 0), (.02, .03), (0, .03)], "Steel", inside = True)\nd.done()\n'
bad, told = [], []

class Side:
    def __init__(self, name, program):
        self.name, self.program, self.top = name, program, os.path.join(top, name)
        self.root = os.path.join(self.top, "work")
        for d in ("home", "cache", "run", "work/art", "other", "tmp"): os.makedirs(os.path.join(self.top, d))
        for f, t in (("art/crate.star", CRATE_STAR), ("fails.star", FAILS), ("bad.star", 'a = Asset("SM_X")\na.box((1, 1), (0, 0, 0), "Oak")\n')): open(os.path.join(self.root, f), "w").write(t)
        shutil.copy(os.path.join(CRATE, "tests/whole/crate.glb"), self.root)
        shutil.copytree(os.path.join(self.root, "art"), os.path.join(self.top, "other/art"))
        self.env = {"PATH": "/usr/bin:/bin", "HOME": self.top + "/home", "XDG_CACHE_HOME": self.top + "/cache", "XDG_RUNTIME_DIR": self.top + "/run", "TMPDIR": self.top + "/tmp", "RELAY_ART_THREADS": "2", "USER": "somebody"}
        self.daemons = []
    def run(self, args, root=None, **env):
        r = subprocess.run([self.program, *args], cwd=root or self.root, env={**self.env, **env}, stdin=subprocess.DEVNULL, capture_output=True, timeout=120)
        return r.returncode, self.plain(r.stdout.decode()), self.plain(r.stderr.decode())
    def plain(self, s):
        s = s.replace(self.top, "{TOP}").replace(os.path.basename(self.program) + "-", "relay-art-")
        s = re.sub(r'("(?:ms|eval_ms|paint_ms|uptime_s|memory_mb|in_use_mb|gb|pid|seconds|things)": ?)[-0-9.e+]+', r"\1", s)
        s = re.sub(r'("(?:parts|assets)": ?\{"entries": ?)\d+(, ?"bytes": ?)\d+(, ?"hits": ?)\d+(, ?"misses": ?)\d+', r"\1\2\3\4", s)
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
def alike(what, a, b):
    told.append(what)
    if os.environ.get("ALL"): print(what, "\n   ", str(b)[:400])
    if a != b: bad.append(f"{what}\n    {str(a)[:900]}\n  C {str(b)[:900]}")
LATER = [0]
def both(what, f):
    a, b = f(sides[0]), f(sides[1])
    if "not in C yet" in str(b): LATER[0] += 1; return a, b
    alike(what, a, b)
    return a, b

def words():
    local = [
        ["spec"], ["spec", "show"], ["spec", "nothing"], ["spec", "--pretty"], ["build", "art/crate.star"], ["build", "art/crate.star", "SM_Crate", "--pretty"], ["build", "art/crate.star", "SM_Crat"], ["build", "fails.star"], ["build", "bad.star"], ["build", "none.star"],
        ["check", "crate.glb"], ["check", "art/crate.star"], ["query", "art/crate.star", '{"bbox": "SM_Crate"}'], ["query", "art/crate.star", "{bbox"], ["query", "art/crate.star"], ["where", "art/crate.star", "0", ".2", "-1e-2"], ["where", "art/crate.star", "0", "x", "1"], ["where", "art/crate.star", "0", "1"], ["where", "art/crate.star", "inf", "nan", "0x10"],
        ["export", "art/crate.star", "out"], ["export", "art/crate.star", "game", "--godot"], ["export", "fails.star", "out"], ["export", "fails.star", "out", "--force"], ["export", "fails.star", "out", "--accept", '[{"check": "inside_out", "of": "Lamp", "why": "one looks at it from within, as a well"}]'], ["export", "fails.star", "out", "--accept", "[{"], ["export", "art/crate.star", "../out"], ["export", "art/crate.star"],
        ["show", "art/crate.star"], ["show", "art/crate.star", "turn=30", "tilt=.5", "title=A crate", "of=[\"SM_Crate\"]"], ["show", "art/crate.star", '{"turn": 3}'], ["show", "art/crate.star", "turn"], ["show", "art/crate.star", "=3"], ["show", "art/crate.star", "a-b=3"], ["show", "art/crate.star", "turn=+5"], ["show", "art/crate.star", "turn=inf"], ["show", "art/crate.star", "size=1."], ["show"],
        ["diff", "art/crate.star", "fails.star"], ["diff", "art/crate.star", "art/crate.star", "--picture"], ["diff", "a"], ["view", "art/crate.star"], ["grain"], ["nothing"], [], ["--pretty"], ["build"], ["stop", "x=3"], ["stop", "force"], ["stop", "force=true"], ["stop", "--force"], ["stats", "--root", "/nowhere/at/all"], ["build", "art/crate.star", "--root", "../other"], ["build", "--root", "other", "art/crate.star"], ["build", "art/crate.star", "--root"], ["build", "a\nb.star"], ["build", "Größe.star"],
        ["rig", "art/crate.star", "x"], ["film", "crate.glb", "{"], 
    ]
    for w in local: both("--local " + " ".join(w), lambda s: s.run(["--local", *w]))
    both("--local stats", lambda s: s.run(["--local", "stats"]))
    files = lambda s: sorted((os.path.relpath(os.path.join(d, f), s.root), open(os.path.join(d, f), "rb").read() if "state.json" not in f else b"") for d, _, fs in os.walk(s.root) for f in fs)
    a, b = files(sides[0]), files(sides[1])
    alike(f"the {len(a)} files of --local", [x[0] for x in a], [x[0] for x in b])
    for x, y in zip(a, b): alike(x[0], x[1], y[1])
    both("write roots", lambda s: s.run(["--local", "build", "art/crate.star"], RELAY_ART_WRITE_ROOTS=s.top + "/other:/nowhere"))
    both("its own write root", lambda s: s.run(["--local", "build", "art/crate.star"], RELAY_ART_WRITE_ROOTS=s.root))
    # And by a daemon the first of them starts.
    both("stop, and there is none", lambda s: s.run(["stop"]))
    for w in local + [["snap", "art/crate.star"], ["review", "art/crate.star"]]:
        if not w or w[0] == "stop" : continue
        both("daemon " + " ".join(w), lambda s: s.run(w))
    both("stats", lambda s: s.run(["stats"]))
    for s in sides:
        socks = [f for f in os.listdir(s.top + "/run") if f.endswith(".sock")]
        alike(f"{s.name}: one socket, its owner's alone", (1, "0o600"), (len(socks), oct(stat.S_IMODE(os.stat(s.top + "/run/" + socks[0]).st_mode))))
    both("stop", lambda s: s.run(["stop"]))
    for s in sides: alike(f"{s.name}: its socket is gone", [], [f for f in os.listdir(s.top + "/run") if f.endswith(".sock")])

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
        end = (143, b"") if p.returncode == 1 and b'"ended":"nobody waited for it any more"' in o else (p.returncode, o)
        out.append((*end, re.sub(r"after about \d+ s, at: .*?\. It", "after about S s, at: W. It", s.plain(e.decode()))))
    alike("told to end", *out)

def children(pid):
    try: return [int(x) for t in os.listdir(f"/proc/{pid}/task") for x in open(f"/proc/{pid}/task/{t}/children").read().split()]
    except OSError: return []
def stop():
    # New in C: what stops the program that makes an asset costs that call and no other, and the recipe is kept.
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
                    if b"worker" in open(f"/proc/{c}/cmdline", "rb").read() and sum(map(int, open(f"/proc/{c}/stat").read().rsplit(")", 1)[1].split()[11:13])) >= 5: hit = c; break
                except OSError: pass
            if hit: os.kill(hit, how); stopped += 1; break
            time.sleep(.005)
        if not hit: raise SystemExit(f"{how.name}: no program at work was found to stop, so nothing was tested")
        a = json.loads(here.get())
        said.append(a["error"]["message"] if not a["ok"] else "")
        alike(f"{how.name}: it is said, and why", True, all(w in said[-1] for w in ("SM_Bang", "stopped the program that made it", f"signal {int(how)} ", "/cache/relay-art/stopped/")))
        alike("and no other call has it", True, json.loads(other.get())["ok"])
        d = s.top + "/cache/relay-art/stopped"
        alike("its recipe is kept", [text], [open(f"{d}/{f}").read() for f in os.listdir(d) if f.endswith(".star")])
    alike("the daemon goes on", True, json.loads(l.ask({"op": "build", "recipe": "bang.star", "assets": ["SM_Crate"], "root": s.root}))["ok"])
    print(f"stop: {stopped} stopped on purpose: {said[0].replace(s.top, '{TOP}')}")
    p.send_signal(signal.SIGTERM); p.wait(20)

try:
    for w in WHICH:
        t, n = time.time(), len(told)
        globals()[w]()
        print(f"{w}: {len(told) - n} held side by side, {time.time() - t:.0f} s", flush=True)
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
print(f"{len(told)} held side by side, {LATER[0]} not in C yet, {len(bad)} unlike")
for b in bad[:int(os.environ.get("SAY", 12))]: print(b)
sys.exit(bool(bad))
