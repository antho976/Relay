#!/usr/bin/env python3
"""pairs.py: recipes made by joining a body and two or three features at random, each run through the real program with its shelf, twice, build and export,
and what comes sorted. Sessions that do not know of each other build features that are never tried together: a look over a crowd stopped the program.
  pairs.py run <program> [from [to]]      recipe after recipe (each number gives the same recipe again), until to, or MINUTES= are over, or it is stopped
  pairs.py one <program> <number|x.star>  one of them, all it says shown
  pairs.py less <program> <number|x.star> [kind]  takes away line after line, word after word while the same thing comes: the shortest recipe that shows it
  pairs.py lessen <program>               the same for one of each sort of thing found so far, EACH= minutes each (6): AT/less/
  pairs.py show <number>                  the recipe alone
  pairs.py sorted                         what was found so far, the like of it together, with the numbers that show it
  pairs.py pairs                          which pairs were tried, how often, and which never
OF= the list of features (people: people.py; things: things.py)  JOBS= how many at once (3), each on THREADS= (1)  LIMIT= seconds an ask may take (900)  AT= where all is kept
(target/pairs/<of>)  FRESH= every how manieth is also made with no shelf and on one thread, and held against the first (8)  ENGINE=unreal|godot (by turns)
What comes, in the order of how bad: stopped (a signal, a guard, a checker), hang, differs (two answers or files not the same), lost (built, but its own check
refuses the export), refused (words of a mistake: whoever reads them judges whether it is one), failed (a check says no), fine."""
import ast, collections, concurrent.futures as cf, hashlib, importlib, json, os, random, re, shutil, signal, subprocess, sys, threading, time
HERE = os.path.dirname(os.path.realpath(__file__)); CRATE = os.path.realpath(HERE + "/../..")
Feature = collections.namedtuple("Feature", "name does on needs share")
OF = os.environ.get("OF", "people"); AT = os.path.realpath(os.environ.get("AT", f"{CRATE}/target/pairs/{OF}")); LIMIT = float(os.environ.get("LIMIT", 900))
FRESH = int(os.environ.get("FRESH", 8)); BAD = ["stopped", "hang", "differs", "lost", "refused", "failed", "fine"]

# ---- a recipe out of features
class Raw(str): pass
def said(v):
    if isinstance(v, Raw): return str(v)
    if isinstance(v, str): return json.dumps(v)
    if isinstance(v, (list, tuple)): return ("[%s]" if isinstance(v, list) else "(%s)" if len(v) != 1 else "(%s,)") % ", ".join(map(said, v))
    if isinstance(v, dict): return "{%s}" % ", ".join(f"{said(k)}: {said(x)}" for k, x in v.items())
    return repr(v)
def call(name, /, *a, **k): return Raw(f"{name}({', '.join([said(x) for x in a] + [f'{n}={said(x)}' for n, x in k.items()])})")
class Dice:
    def __init__(self, seed): self.r = random.Random(seed)
    def may(self, p=.5): return self.r.random() < p
    def one(self, of): return of[self.r.randrange(len(of))]
    def num(self, a, b): return round(self.r.uniform(a, b), 2 if b - a > .2 else 3)
    def whole(self, a, b): return self.r.randint(a, b)
    def pick(self, of, least, most=3): return self.r.sample(of, min(len(of), self.r.randint(least, most)))
    def some(self, p, **k): return {n: v for n, v in k.items() if self.r.random() < p}
    def raw(self, s): return Raw(s)
class Made:
    """What stands so far. say(stage, line): lines come out in the order of their stage; first: before all; post: after done(); last: at the end."""
    def __init__(self): self.is_, self.lines, self.paint, self.more, self.first, self.post, self.last, self.clips, self.files, self.paint_body = set(), [], {}, [], [], [], [], [], set(), None; self.head = 'f = Figure("SK_X")'; self.done = "f.done()"
    def say(self, stage, line): self.lines.append((stage, len(self.lines), line))
    def text(self, d):
        paint = " | ".join(([self.paint_body] if self.paint_body else []) + ([("{" + ", ".join(f"{json.dumps(k)}: {v}" for k, v in self.paint.items()) + "}")] if self.paint else []) + self.more)
        return "\n".join(self.first + ([self.head] if self.head else []) + [l for _, _, l in sorted(self.lines, key=lambda x: x[:2])] + ([f"f.texture({paint}, size={d.one([512, 512, 1024])})"] if paint else []) + ([self.done] if self.done else []) + self.post + self.last) + "\n"
def fits(f, m): return (not f.on or f.on & m.is_) and f.needs <= m.is_
def make(number, tried):
    """Recipe `number`: a body, then the features whose pairs were tried least. The number, the lists and `tried` give it; what was made is kept as text."""
    lib = importlib.import_module(OF); d = Dice(f"{OF} {number}"); m = Made(); names = []
    def weigh(of, count): return min(of, key=lambda f: (count(f) / f.share, d.r.random()))
    b = weigh(d.r.sample(lib.BODIES, max(1, len(lib.BODIES) * 2 // 3)), lambda f: tried[f.name, f.name]); b.does(d, m); names.append(b.name)
    for _ in range(d.one([2, 3, 3, 4])):
        can = [f for f in lib.FEATURES if fits(f, m) and f.name not in names]
        if not can: break
        f = weigh(d.r.sample(can, max(1, len(can) // 3)), lambda f: sum(tried[tuple(sorted((f.name, n)))] for n in names)); f.does(d, m); names.append(f.name)
    return m.text(d), names, sorted(m.files)

# ---- through the program
STOPPED = re.compile(r"AddressSanitizer|UndefinedBehavior|MemorySanitizer|ThreadSanitizer|runtime error:|\bgive_up\b|stopped the program that worked|\bsignal \d|this is a mistake of relay-art|out of memory", re.I)
VARY = re.compile(r'("(?:ms|eval_ms|paint_ms|uptime_s|draw_ms|encode_ms|render_ms|memory_mb|in_use_mb|gb|pid|seconds|scene_mb|things|took|cached|reused|made|kept|built|unchanged)": ?)(?:[-0-9.e+]+|true|false|"[^"]*"|\[[^\]]*\]|\{[^{}]*\})')
def plain(t, top):
    t = re.sub(r"(?m)^relay-art: \d+ s.*\n", "", t.replace(top, "{TOP}")); t = VARY.sub(r"\1_", t); t = re.sub(r',?\s*"time": ?("[^"]*"|\{[^{}]*\})', "", t)
    return re.sub(r'("(?:key|build|of_build|drawn_as)": ?)"[0-9a-f]{12,64}"', r"\1K", t)
def kind_of(t):
    """The words of a mistake without its numbers, names and places: what is the like of it."""
    t = re.sub(r"(, | )(near|at) \w* ?(at )?\(?-?[\d.].*", "", t); t = re.sub(r"/[\w/.-]+|\bx\.star:\d+(:\d+)?", "_", t); t = re.sub(r"-?\d+(\.\d+)?|(?<![\w])-?\.\d+", "#", t); return re.sub(r"(#[ ,]*)+", "# ", t)[:230]
def files_of(d):
    out = {}
    for p, _, fs in os.walk(d):
        for x in fs:
            q = os.path.join(p, x); b = open(q, "rb").read()
            if x.endswith((".json", ".last")) or b[:1] == b"{": b = plain(b.decode(errors="replace"), "\0").encode()
            out[os.path.relpath(q, d)] = hashlib.sha256(b).hexdigest()[:20]
    return out
RUNNING = set()
class Work:
    def __init__(self, program, top, shelf=None, threads=int(os.environ.get("THREADS", 1))):
        self.program = program; self.top = top; self.w = top + "/work"; shelf = shelf or f"{AT}/shelf/{hash_of(repr(os.stat(program)[6:9])):08x}"      # one for each program: what another kept is not its answer
        for x in (self.w, top + "/home", top + "/run", top + "/tmp", shelf): os.makedirs(x, exist_ok=True)
        self.env = {"PATH": "/usr/bin:/bin", "HOME": top + "/home", "XDG_CACHE_HOME": shelf, "XDG_RUNTIME_DIR": top + "/run", "TMPDIR": top + "/tmp", "RELAY_ART_THREADS": str(threads), "RELAY_ART_GPU": "0", "RELAY_ART_FULL": "1",
            "ASAN_OPTIONS": "detect_leaks=0:allocator_may_return_null=1", "UBSAN_OPTIONS": "print_stacktrace=1", **{k: v for k, v in os.environ.items() if k in ("ASAN_SYMBOLIZER_PATH", "MSAN_OPTIONS", "TSAN_OPTIONS")}}
    def ask(self, *a):
        t = time.time(); p = subprocess.Popen([self.program, "--local", *a], cwd=self.w, env=self.env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.PIPE, start_new_session=True); RUNNING.add(p)
        try: o, e = p.communicate(timeout=LIMIT); end = p.returncode
        except subprocess.TimeoutExpired: os.killpg(p.pid, signal.SIGKILL); o, e = p.communicate(); end = "late"
        RUNNING.discard(p); return {"ask": a, "end": end, "out": o.decode(errors="replace"), "err": e.decode(errors="replace"), "s": round(time.time() - t, 1)}
def words(r):
    """What an answer says is wrong: [(kind, words)]."""
    if r["end"] == "late": return [("hang", f"{r['ask'][0]}: not done in {LIMIT:.0f} s")]
    all_ = r["out"] + r["err"]
    if isinstance(r["end"], int) and (r["end"] < 0 or r["end"] > 1) or STOPPED.search(all_):
        m = re.search(r"(?m)^.*(?:ERROR: \w+Sanitizer|runtime error:|stopped|signal|out of memory).*$", all_); at = re.findall(r"#\d+ 0x\w+ in (\w+)", all_)[:6]
        return [("stopped", f"{r['ask'][0]}: end {r['end']}: {(m[0] if m else all_[-400:]).strip()[:400]} {' < '.join(at)}")]
    try: a = json.loads(r["out"])
    except ValueError: a = None
    if a is None: return [("refused", (r["err"] or r["out"]).strip()[:900])] if r["end"] else []
    out = []
    e = a.get("error")
    if e and not (isinstance(a.get("failed"), list) and a["failed"]): out.append(("refused", (" ".join(str(x) for x in (e.get("message"), e.get("fix"), "line %s" % (e.get("at") or {}).get("line", "?")) if x) if isinstance(e, dict) else str(e))[:900]))
    for f in a["failed"] if isinstance(a.get("failed"), list) else []: out.append(("failed", f"{f.get('check', '')}: {f.get('says') or f.get('message') or f}"[:600] if isinstance(f, dict) else str(f)[:600]))
    def seek(x, name):
        if isinstance(x, dict):
            if x.get("level") == "error" or x.get("severity") == "error": out.append(("failed", f"{x.get('check', '')}: {x.get('message') or x.get('what') or x}"[:600])); return
            for k, v in x.items(): seek(v, k)
        elif isinstance(x, list):
            for v in x: seek(v, name)
    seek({k: v for k, v in a.items() if k != "failed"}, "")
    if not out and r["end"]: out.append(("refused", (r["err"] or r["out"])[:900]))
    return list(dict.fromkeys(out))
def through(program, text, files, top, fresh=False, engine=None, short=False):
    """All asks of one recipe; [(kind, words)] and what was said."""
    shutil.rmtree(top, ignore_errors=True); w = Work(program, top); open(w.w + "/x.star", "w").write(text)
    if files: shutil.copytree(AT + "/in", w.w + "/in")
    found, all_ = [], []; engine = engine or "unreal"
    def ask(*a, of=w):
        r = of.ask(*a); all_.append(r); return r
    def bad(l): return [x for x in l if x[0] in ("stopped", "hang")]
    b = ask("build", "x.star"); found += words(b)
    if short or bad(found): return found, all_
    if any(k == "refused" for k, _ in found):
        r = ask("build", "x.star"); return found + bad(words(r)) + ([] if plain(r["out"] + r["err"], w.top) == plain(b["out"] + b["err"], w.top) else [("differs", "build: the second refusal is another one")]), all_
    b2 = ask("build", "x.star"); found += bad(words(b2))
    if not bad(found) and [x for x in words(b2)] != words(b): found.append(("differs", "build, the second time: " + kind_of(str(set(words(b)) ^ set(words(b2))))[:300]))
    fine = not found; go = ["--godot"] if engine == "godot" else []
    e = ask("export", "x.star", "a", *go); said_ = words(e)
    if fine and [x for x in said_ if x[0] in ("refused", "failed")]: found += [("lost", t) for k, t in said_ if k in ("refused", "failed")]
    found += bad(said_)
    if bad(found): return found, all_
    if not fine and "render" not in text:
        # Refused for its checks: once more with each accepted, for what lies behind them.
        try: of = sorted({(x["check"], x.get("clip") or x.get("of") or x.get("name") or "") for x in json.loads(e["out"])["failed"]})
        except (ValueError, KeyError, TypeError): of = []
        if of: go += ["--accept", json.dumps([{"check": c, "of": o, "why": "seen from the street through a window, never nearer than ten metres"} for c, o in of])]; r = ask("export", "x.star", "a", *go); found += bad(words(r)); e = r
    if e["end"] == 0:
        r = ask("export", "x.star", "b", *go); found += bad(words(r)); x, y = files_of(w.w + "/a"), files_of(w.w + "/b"); un = sorted(k for k in set(x) | set(y) if x.get(k) != y.get(k))
        if un and not bad(found): found.append(("differs", f"export, the second time, {engine}: " + kind_of(", ".join(un))))
        for g in sorted(k for k in x if k.endswith(".glb"))[:3]:
            r = ask("check", "a/" + g); found += bad(words(r)) + [("lost", "check of the .glb: " + t) for k, t in words(r) if k == "refused"]
        if fresh:
            z = Work(program, top + "/fresh", shelf=top + "/fresh/shelf", threads=1); open(z.w + "/x.star", "w").write(text)
            if files: shutil.copytree(AT + "/in", z.w + "/in")
            r = ask("export", "x.star", "a", *go, of=z); found += bad(words(r)); y = files_of(z.w + "/a"); un = sorted(k for k in set(x) | set(y) if x.get(k) != y.get(k))
            if un and not bad(found): found.append(("differs", f"export with no shelf and on one thread, {engine}: " + kind_of(", ".join(un))))
    for n in re.findall(r'(?m)^render\("(\w+)"', text):
        for _ in range(2): r = ask("render", "x.star", "name=" + n); found += [x for x in words(r) if x[0] in ("stopped", "hang", "refused")]
    if re.search(r"(?m)^f\.clip\(", text) and hash_of(text) % 3 == 0:
        n = re.search(r'(?m)^f\.clip\("(\w+)"', text)[1]
        r = ask("film", "x.star", "figure=SK_X", "clip=" + n, "size=120"); found += [("lost", "film: " + t) if k == "refused" else (k, t) for k, t in words(r) if k in ("stopped", "hang", "refused")]
    return list(dict.fromkeys(found)), all_
def hash_of(t): return int(hashlib.sha256(t.encode()).hexdigest()[:8], 16)
def worst(found): return min((BAD.index(k) for k, _ in found), default=len(BAD) - 1)

# ---- what is kept: AT/log.jsonl a line a recipe, AT/recipes/<number>.star
def log():
    p = AT + "/log.jsonl"; return [json.loads(l) for l in open(p)] if os.path.exists(p) else []
def tried_in(l):
    t = collections.Counter()
    for x in l:
        for i, a in enumerate(x["of"]):
            t[a, a] += 1
            for b in x["of"][i + 1:]: t[tuple(sorted((a, b)))] += 1
    return t
def ready(program):
    """The files recipes ask for (in/*.glb): made by the program itself, once."""
    lib = importlib.import_module(OF)
    for name, (text, made) in getattr(lib, "INPUTS", {}).items():
        to = f"{AT}/in/{name}"
        if os.path.exists(to): continue
        os.makedirs(AT + "/in", exist_ok=True); w = Work(program, AT + "/inputs"); open(w.w + "/i.star", "w").write(text); r = w.ask("export", "i.star", "o")
        if r["end"]: sys.exit(f"the file {name} does not come: {r['out'][:900]}{r['err'][:900]}")
        shutil.copy(w.w + "/o/" + made, to)
def recipe_of(what):
    if what.endswith(".star"): t = open(what).read(); return t, "in/" in t
    p = f"{AT}/recipes/{what}.star"
    if os.path.exists(p): t = open(p).read(); return t, "in/" in t
    t, _, f = make(int(what), tried_in(log())); return t, bool(f)
def run(program, a=None, to=None):
    ready(program); os.makedirs(AT + "/recipes", exist_ok=True); l = log(); tried = tried_in(l); lock = threading.Lock(); n = int(a) if a else max([x["n"] for x in l], default=0) + 1; to = int(to) if to else 10 ** 9
    end = time.time() + 60 * float(os.environ.get("MINUTES", 1e9)); out = open(AT + "/log.jsonl", "a"); engines = os.environ.get("ENGINE", "unreal godot").split()
    def worker(k):
        nonlocal n
        while time.time() < end and not os.path.exists(AT + "/stop"):
            with lock:
                if n > to: return
                me = n; n += 1; text, names, files = make(me, tried); tried.update(tried_in([{"of": names}])); open(f"{AT}/recipes/{me}.star", "w").write(text)
            t = time.time()
            try: found, all_ = through(program, text, files, f"{AT}/at/{k}", fresh=me % FRESH == 0, engine=engines[me % len(engines)])
            except Exception as e: found, all_ = [("refused", f"pairs.py itself: {e!r}")], []
            if time.time() > end + 1e8: return
            x = {"n": me, "of": names, "s": round(time.time() - t), "most": max([r["s"] for r in all_], default=0), "found": found}
            with lock: out.write(json.dumps(x) + "\n"); out.flush(); print(f"{me} {x['s']} s {BAD[worst(found)]}: {' '.join(names)}" + "".join(f"\n    {k}: {t[:200]}" for k, t in found[:4]), flush=True)
    j = int(os.environ.get("JOBS", 3)); ts = [threading.Thread(target=worker, args=(k,)) for k in range(j)]; [t.start() for t in ts]; [t.join() for t in ts]

# ---- the shortest recipe that shows it
def lesser(text):
    """Every recipe that is this one with one thing left out: a line, an option, a thing of a list."""
    tree = ast.parse(text); seen = {text}
    def out(t):
        try: s = ast.unparse(t) + "\n"
        except Exception: return None
        if s in seen: return None
        seen.add(s); return s
    for i in reversed(range(len(tree.body))):
        t = ast.parse(text); del t.body[i]; s = out(t)
        if s: yield s
    many = len(list(ast.walk(tree)))
    for i in range(many):
        for field in ("keywords", "elts", "keys", "link", "body", "or"):
            t = ast.parse(text); x = list(ast.walk(t))[i]
            if field == "link":
                # c.walk(1).look(3): either without the other
                if not (isinstance(x, ast.Call) and isinstance(x.func, ast.Attribute) and isinstance(x.func.value, ast.Call)): continue
                y = x.func.value; x.func, x.args, x.keywords = y.func, y.args, y.keywords; s = out(t)
                if s: yield s
            elif field == "or":
                if not (isinstance(x, ast.BinOp) and isinstance(x.op, ast.BitOr)): continue
                for side in ("left", "right"):
                    t = ast.parse(text); x = list(ast.walk(t))[i]
                    for p in ast.walk(t):
                        for n, v in ast.iter_fields(p):
                            if v is x: setattr(p, n, getattr(x, side))
                            elif isinstance(v, list) and any(q is x for q in v): v[[q is x for q in v].index(True)] = getattr(x, side)
                    s = out(t)
                    if s: yield s
            else:
                l = getattr(x, field, None)
                if not isinstance(l, list) or isinstance(x, (ast.Module, ast.For)) or (field == "elts" and isinstance(x, ast.Tuple)): continue
                for k in range(len(l)):
                    t = ast.parse(text); x = list(ast.walk(t))[i]; del getattr(x, field)[k]
                    if field == "keys": del x.values[k]
                    s = out(t)
                    if s: yield s
def less(program, what, kind=None, top=None, end=1e18, say=print):
    """The shortest recipe that shows the worst of what comes, or `kind`, a sort of it or some of its words."""
    text, files = recipe_of(what); text = ast.unparse(ast.parse(text)) + "\n"; top = top or f"{AT}/at/less{os.getpid()}"; found = []
    # What the first build says is asked for by the build alone.
    for short in (True, False):
        found = [x for x in through(program, text, files, top, fresh=not short, short=short)[0] if not kind or x[0] == kind or kind in x[1] or kind in kind_of(x[1])]
        if found: break
    if not found: return None, None
    k0, t0 = min(found, key=lambda x: BAD.index(x[0])); want = (k0, kind_of(t0)[:60]); say("looking for", want, flush=True)
    def shows(t): return any((k, kind_of(w)[:60]) == want for k, w in through(program, t, "in/" in t, top, fresh=not short, short=short)[0])
    again = True
    while again and time.time() < end:
        again = False
        for t in lesser(text):
            if time.time() > end: break
            if shows(t): text = t; again = True; say(f"--- {len(text)} letters\n{text}", flush=True); break
    shutil.rmtree(top, ignore_errors=True); return text, f"{k0}: {t0}"
def lessen(program):
    """Each sort of thing found so far made as short as it goes in EACH= minutes (6), kept in AT/less/."""
    each = 60 * float(os.environ.get("EACH", 6)); os.makedirs(AT + "/less", exist_ok=True); by = {}; end = time.time() + 60 * float(os.environ.get("MINUTES", 1e9))
    for x in log():
        for k, t in x["found"]:
            if k in ("stopped", "hang", "differs", "lost", "failed"): by.setdefault((k, kind_of(t)[:60]), (x["s"], x["n"]))
    def one(w):
        (k, t), (_, n) = w; to = f"{AT}/less/{hash_of(k + t):08x}.star"
        if os.path.exists(to) or time.time() > end: return
        text, what = less(program, str(n), t, f"{AT}/at/less{hash_of(k + t)}", time.time() + each, lambda *a, **k: None)
        with open(to, "w") as f: f.write(f"# {n}, {what or 'does not come again: ' + k + ' ' + t}\n{text or ''}")
        print(open(to).read(), flush=True)
    with cf.ThreadPoolExecutor(int(os.environ.get("JOBS", 3))) as x: list(x.map(one, sorted(by.items(), key=lambda w: (BAD.index(w[0][0]), w[1]))))
def main():
    sys.path.insert(0, HERE); sys.modules["pairs"] = sys.modules["__main__"]; a = sys.argv[1:]
    if not a: sys.exit(__doc__)
    if a[0] == "run": run(os.path.realpath(a[1]), *a[2:4])
    elif a[0] == "one":
        ready(os.path.realpath(a[1])); text, files = recipe_of(a[2]); print(text); found, all_ = through(os.path.realpath(a[1]), text, files, f"{AT}/at/one{os.getpid()}", fresh="FRESH" in os.environ, engine=os.environ.get("ENGINE"))
        for r in all_: print(f"--- {' '.join(map(str, r['ask']))[:200]}: end {r['end']}, {r['s']} s\n{r['out'][:int(os.environ.get('LONG', 1500))]}{r['err'][:3000]}")
        print("\n".join(f"=== {k}: {t}" for k, t in found) or "=== fine")
    elif a[0] == "less":
        ready(os.path.realpath(a[1])); text, what = less(os.path.realpath(a[1]), *a[2:4]); print(f"=== {what}\n{text}" if text else "nothing comes of it")
    elif a[0] == "lessen": ready(os.path.realpath(a[1])); lessen(os.path.realpath(a[1]))
    elif a[0] == "show": print(recipe_of(a[1])[0])
    elif a[0] == "sorted":
        l = log(); by = collections.defaultdict(list); first = {}
        for x in l:
            for k, t in x["found"]:
                if x["n"] not in by[k, kind_of(t)]: by[k, kind_of(t)].append(x["n"])
                first.setdefault((k, kind_of(t)), t)
        for (k, w), ns in sorted(by.items(), key=lambda x: (BAD.index(x[0][0]), -len(x[1]))): print(f"{k} x{len(ns)} ({' '.join(map(str, ns[:6]))}): {first[k, w][:int(os.environ.get('LONG', 320))]}")
        c = collections.Counter(BAD[worst(x["found"])] for x in l); print(f"{len(l)} recipes in {sum(x['s'] for x in l) / 3600:.1f} hours of work: " + ", ".join(f"{c[k]} {k}" for k in BAD if c[k]))
    elif a[0] == "pairs":
        lib = importlib.import_module(OF); t = tried_in(log()); names = [f.name for f in lib.FEATURES]; pairs = [(x.name, y.name) for i, x in enumerate(lib.BODIES + lib.FEATURES) for y in lib.FEATURES[max(0, i + 1 - len(lib.BODIES)):]]
        got = [p for p in pairs if t[tuple(sorted(p))]]; print(f"{len(got)} of {len(pairs)} pairs were tried (some never can be: a saddle and a hat)"); print("never:", ", ".join("+".join(p) for p in pairs if p not in set(got)))
    else: sys.exit(__doc__)
if __name__ == "__main__": main()
