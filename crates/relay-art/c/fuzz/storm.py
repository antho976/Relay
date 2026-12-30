#!/usr/bin/env python3
"""storm.py <program> [secs=60] [clients=6] [wait=200] [trouble=1] [seed=1]: a daemon of its own in a folder of its own, asked by many at once who behave badly: lines that are no
JSON, that end in the middle, that are huge; whoever asks goes away before the answer; the processes at work are killed under it; files of the worktree and the
shelf change while they are read. <program>: built with the checkers (`fuzz/faults.sh storm` makes one for memory and one for threads, and asks both).
Always wanted: the daemon stays; each whole line that is waited for gets one answer, in JSON, with its id, `ok` or a reason; what was not disturbed is
answered as when nobody else was there; not a word of the checkers anywhere. Ends 1 if not so."""
import collections, json, os, random, re, shutil, signal, socket, subprocess, sys, tempfile, threading, time

program = os.path.abspath(sys.argv[1])
said = dict(w.split("=", 1) for w in sys.argv[2:])
wait, secs, clients, seed = float(said.get("wait", 200)), float(said.get("secs", 60)), int(said.get("clients", 6)), int(said.get("seed", 1))
top = tempfile.mkdtemp(prefix="art-storm-")
root = top + "/w"
os.makedirs(root)
RECIPE = 'a = Asset("SM_%d")\na.box((.%d, .4, .3), (0, 0, .15), "Oak")\na.done()\nb = Asset("SM_Pole")\nb.lathe([(0, 0), (.02, 0), (.02, .3), (0, .3)], "Steel")\nb.done()\n'
for i in range(4):
    with open(f"{root}/r{i}.star", "w") as f: f.write(RECIPE % (i, i + 3))
shutil.copy(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../tests/whole/crate.glb"), root)
sock = top + "/s"
env = {k: v for k, v in os.environ.items() if not k.startswith(("RELAY_", "XDG_"))}
env.update(XDG_CACHE_HOME=top + "/cache", XDG_RUNTIME_DIR=top, RELAY_ART_SOCKET=sock, RELAY_ART_GPU="0", RELAY_ART_THREADS="2", HOME=top, RELAY_ART_FULL="1",
           ASAN_OPTIONS="detect_leaks=0:handle_abort=0", TSAN_OPTIONS="halt_on_error=1:report_signal_unsafe=0")
log = open(top + "/log", "wb")
daemon = subprocess.Popen([program, "serve", "--idle-secs", "600"], cwd=root, env=env, stdin=subprocess.DEVNULL, stdout=log, stderr=log)
BAD = re.compile(r"(AddressSanitizer|ThreadSanitizer|runtime error|place \d+ of a list|another memory than|relay-art, C:).*")
bad, done, lock = collections.OrderedDict(), collections.Counter(), threading.Lock()


def tell(what):
    with lock:
        if what[:120] not in bad: print("FOUND", what[:600], flush=True)
        bad[what[:120]] = bad.get(what[:120], 0) + 1


def calls(r):
    n = r.randrange(4)
    p = f"r{n}.star"
    return r.choice([
        {"op": "build", "recipe": p}, {"op": "check", "path": p}, {"op": "check", "path": "crate.glb"}, {"op": "query", "recipe": p, "q": {"bbox": "SM_Pole"}}, {"op": "export", "recipe": p, "dir": f"out{r.randrange(3)}"},
        {"op": "view", "recipe": p, "asset": "SM_Pole", "size": 24}, {"op": "render", "path": p, "of": ["SM_Pole"], "size": 16, "samples": 1, "out": f"p{r.randrange(3)}.png"}, {"op": "ping"}, {"op": "stats"}, {"op": "now"},
        {"op": "snap", "path": p, "label": "x"}, {"op": "show", "path": p, "title": "t"}, {"op": "brief", "path": p, "asset": "SM_Pole", "set": {"must": ["a foot"]}}, {"op": "spec", "topic": "solid"}, {"op": "convert", "path": "crate.glb", "out": f"c{r.randrange(3)}.glb"}])


def spoilt(r, b):
    how = r.randrange(7)
    b = bytearray(b)
    if how == 0: b[r.randrange(len(b))] = r.randrange(256)
    elif how == 1: del b[r.randrange(len(b)):]
    elif how == 2: b = bytearray(r.randbytes(r.choice((1, 60, 5000))))
    elif how == 3: b = bytearray(b"[" * r.choice((10, 1000, 100000)))
    elif how == 4: b = bytearray(b'{"op":"build","recipe":"' + b"x" * r.choice((300, 70000, 3000000)) + b'"}')
    elif how == 5: b[1:1] = b'"id":"' + b"i" * r.choice((3, 5000, 70000)) + b'",'
    return bytes(b).replace(b"\n", b" ")


def client(k):
    r = random.Random(seed * 1000 + k)
    end = time.time() + secs
    while time.time() < end and daemon.poll() is None:
        try:
            s = socket.socket(socket.AF_UNIX)
            s.settimeout(wait)
            s.connect(sock)
        except OSError:
            time.sleep(.2)
            continue
        waits, got, closes, sent = {}, b"", False, []
        try:
            for _ in range(r.randrange(1, 6)):
                q = {**calls(r), "root": root}
                i = r.randrange(1 << 30)
                line = json.dumps({**q, "id": i}).encode()
                way = r.randrange(10)
                sent.append(b"%d " % way + line)
                if way < 6:
                    waits[i] = q
                    # In pieces, now and then.
                    for at in range(0, len(line), n := r.choice((len(line), 7, 50))): s.sendall(line[at:at + n])
                    s.sendall(b"\n")
                elif way < 9:
                    line = spoilt(r, line)
                    s.sendall(line + b"\n")
                    done["spoilt"] += 1
                    # One that is no text closes the line: nobody is told more.
                    try: line.decode()
                    except ValueError: closes = True
                else: s.sendall(line[:r.randrange(len(line))]); done["cut"] += 1; break
                if r.randrange(4) == 0: break
            if r.randrange(4) == 0: done["left"] += 1; continue
            while waits:
                x = s.recv(1 << 16)
                if not x: break
                got += x
                while b"\n" in got:
                    l, got = got.split(b"\n", 1)
                    try: a = json.loads(l)
                    except ValueError: tell(f"an answer that is no JSON: {l[:200]!r}"); continue
                    if not a.get("ok") and not ((a.get("error") or {}).get("message") or "").strip(): tell(f"refused without a reason: {l[:200]!r}")
                    if a.get("id") is None and not any(x[:1] in b"678" for x in sent): tell(f"an answer without its id: {l[:300]!r}")
                    q = waits.pop(a.get("id"), None) if isinstance(a.get("id"), int) else None
                    if q:
                        done["killed under it" if a.get("stopped") == 9 else "answered" if a.get("ok") else "refused"] += 1
                        m = (a.get("error") or {}).get("message") or ""
                        if "stopped" in a and a["stopped"] != 9: tell(f"stopped: {q} {m[:400]}")
            for q in waits.values():
                if closes: done["closed on"] += 1
                else: tell(f"never answered: {q['op']}")
        except socket.timeout:
            # Is it still at it, or did an answer get lost?
            at = b"nothing: it does not answer that either"
            try:
                with socket.socket(socket.AF_UNIX) as o:
                    o.settimeout(60); o.connect(sock); o.sendall(b'{"op":"stats","id":1}\n'); at = o.recv(1 << 16)
            except OSError: pass
            tell(f"no answer in {wait:.0f} s: {[q['op'] for q in waits.values()]}")
            print("     sent:", [x[:160] for x in sent][-6:], "\n     it says:", at[:900], flush=True)
        except OSError as e: done[f"closed: {e.strerror}"] += 1
        finally: s.close()


def trouble():
    """The processes at work are killed, files change under them."""
    r = random.Random(seed)
    end = time.time() + secs
    while time.time() < end and daemon.poll() is None:
        time.sleep(r.random() * 2 / float(said.get("trouble", 1)))
        how = r.randrange(5)
        if how == 0:
            for t in os.listdir(f"/proc/{daemon.pid}/task"):
                try: kids = open(f"/proc/{daemon.pid}/task/{t}/children").read().split()
                except OSError: continue
                if not kids: continue
                try: os.kill(int(r.choice(kids)), signal.SIGKILL); done["killed"] += 1
                except ProcessLookupError: pass         # it has ended by itself
                break
        elif how == 1:
            i = r.randrange(4)
            with open(f"{root}/r{i}.star.new", "w") as f: f.write(RECIPE % (i, r.randrange(1, 9)))
            os.replace(f"{root}/r{i}.star.new", f"{root}/r{i}.star")
        elif how == 2: shutil.rmtree(f"{root}/out{r.randrange(3)}", ignore_errors=True)
        elif how == 3: shutil.rmtree(top + "/cache", ignore_errors=True); done["shelf gone"] += 1
        elif how == 4:
            with open(f"{root}/art.toml", "wb") as f: f.write(r.choice((b"", b"[rules]\nclose = false\n", r.randbytes(40))))


try:
    all_ = [threading.Thread(target=client, args=(k,)) for k in range(clients)] + [threading.Thread(target=trouble)]
    for t in all_: t.start()
    for t in all_: t.join()
    if daemon.poll() is not None: tell(f"the daemon ended with {daemon.poll()}")
    else:
        daemon.send_signal(signal.SIGTERM)
        try: daemon.wait(60)
        except subprocess.TimeoutExpired: tell("the daemon does not end when it is told to"); daemon.kill()
    texts = [top + "/log"] + [os.path.join(d, n) for d, _, names in os.walk(top + "/cache") for n in names if n.endswith(".txt")]
    for p in texts:
        for m in list(BAD.finditer(open(p, errors="replace").read()))[:5]: tell("the checkers: " + m[0] + " | " + open(p, errors="replace").read()[m.start():m.start() + 3000 if len(bad) < 3 else 0].replace("\n", " / "))
    print(f"storm: {dict(done)}, {len(bad)} kinds found")
    sys.exit(bool(bad))
finally:
    if daemon.poll() is None: daemon.kill()
    if said.get("keep"): shutil.copy(top + "/log", said["keep"])
    shutil.rmtree(top, ignore_errors=True)
