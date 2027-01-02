"""relay-art for your own Python: arrays in, one job, arrays back. `relay-art door relay_art.py` wrote this file; numpy is all it needs.

    import relay_art as ra
    high = ra.Mesh(v, f, c=colours, mat="Bronze")              # metres, Z up, the front to -Y; triangles anticlockwise from outside
    low  = high.fewer(tris=6000).unwrap(2048)                  # any call of a solid is one of a mesh
    maps = low.bake(high, 2048)                                # {"normal", "ao", "color"} as uint8 pictures
    low.write("SM_Bell.glb", {"Bronze": {**maps, "rough": .35, "metal": 1}}, far=[.5, .2], collide="mesh")
    low.check(); picture = low.look("3/4", near=[0, 0, 1])      # what is wrong with it is said, and stands in low.told

What is wrong with an array is a relay_art.Wrong that says which row and number.
"""
import atexit, base64, concurrent.futures, contextvars, ctypes, difflib, fnmatch, hashlib, inspect, json, linecache, os, re, shutil, signal, socket, struct, subprocess, sys, threading, time, types, urllib.parse, warnings, weakref, zlib
import numpy as np

PROGRAM = ""                # which program wrote this; RELAY_ART goes before it, and the one on PATH is the last
root = None                 # the folder every path is inside; None: the current one
__all__ = ["Mesh", "Bones", "Wrong", "solid", "cloth", "forge", "world", "tex", "asset", "said", "npz", "one_skin", "surface", "seen", "lots", "glowing", "noise", "cells", "strokes", "outline", "balls", "melt", "carve", "curve", "cords", "sheet", "limbs", "grasp", "works", "face", "read", "ask", "picture"]


def _f64(x):
    """`x` in double numbers, a list of one still a list: numpy before 2 makes a bare number of it where its float64 is called."""
    x = np.array(x, np.float64)
    return x if x.ndim else x[()]


def _short(x):
    """Words no longer than some lines: of a row of numbers the first few, of what is long still its begin and its end."""
    if len(x) > 600:
        one = r"(?:[-+.\deE]+|True|False|None)"
        x = re.sub(rf"((?:{one}[\s,;\[\]()]+){{6}})(?:{one}[\s,;\[\]()]+){{12,}}(?={one})", lambda m: m[1] + ".. ", x)
    return x if len(x) <= 1600 else f"{x[:1100]} .. ({len(x) - 1400} letters more) .. {x[-300:]}"


class Wrong(ValueError):
    """What cannot be done; .why, and .fix, what to do instead, where that is known."""
    def __init__(self, why, fix=None):
        why, fix = _short(str(why)), _short(str(fix)) if fix else fix
        super().__init__(f"{why}. Fix: {fix}" if fix else why)
        self.why, self.fix = why, fix


class _NoCall(Wrong, AttributeError):
    """A name that is not there: hasattr() is False."""


# ---- the program
_mine, _said = threading.local(), {}
_FOLDER = ".relay-art/door"


def _program():
    for p in (os.environ.get("RELAY_ART"), PROGRAM, shutil.which("relay-art")):
        if p and os.path.exists(p):
            return p
    raise Wrong("the program relay-art is not found", "set RELAY_ART to where it is")


def _where(again=False):
    key = (os.environ.get("RELAY_ART_SOCKET"), os.environ.get("XDG_CACHE_HOME"))
    if again or key not in _said:
        r = subprocess.run([_program(), "door"], capture_output=True, text=True)
        if r.returncode:
            raise Wrong((r.stderr or r.stdout).strip() or "relay-art does not start")
        _said[key] = json.loads(r.stdout)
    return _said[key]


def _line(ask, again):
    w = _where(again)
    if again or getattr(_mine, "of", None) != (os.getpid(), w["socket"]):
        _mine.line = socket.socket(socket.AF_UNIX)
        _mine.line.connect(w["socket"])
        _mine.of = (os.getpid(), w["socket"])
    s, got = _mine.line, []
    try:
        s.sendall((json.dumps({**w.get("with", {}), **ask}) + "\n").encode())
        while not got or not got[-1].endswith(b"\n"):
            b = s.recv(1 << 20)
            if not b:
                raise ConnectionError("relay-art closed the connection")
            got.append(b)
    except BaseException:
        s.close()           # whoever waits no longer: the work ends too
        _mine.of = None
        raise
    return json.loads(b"".join(got))


def ask(op, **options):
    """Any call of the program (view, check, query, rig, film, render, build ..), its options as they are there; the answer as a dict. Where it takes a file, a Mesh or
    ra.npz(..) goes too; the arrays of an .npz it then answers with are under "arrays"."""
    files, names = [], {}
    if isinstance(m := options.get("path"), Mesh) and m.bones is not None and op not in ("settle", "rays", "door"):
        # Arrays alone have no bones.
        a = m._filed(lambda p: ask(op, **{**options, "path": p}), None, True, m.clips, None)
        return {k: re.sub(r"\bSK_in\d+-\d+-\d+", "SK_Mesh", x) if isinstance(x, str) and k not in ("path", "out", "preview") else x for k, x in a.items()}

    def file(x):
        if isinstance(x, (Mesh, npz)):
            files.append(_path(".npz"))
            names[files[-1]] = ", ".join(x.mats) if isinstance(x, Mesh) else "the mesh"
            np.savez(_real(files[-1]), **(x._arrays() if isinstance(x, Mesh) else x.arrays))
            return files[-1]
        return [file(y) for y in x] if isinstance(x, (list, tuple)) else x
    on = options.get("on") if op == "settle" else None
    options = {k: file(v) for k, v in options.items()}
    called = {f: f"on[{i}]" + ("" if (n := names.get(f, "Body")) == "Body" else f" ({n})") for i, f in enumerate(options["on"])} if isinstance(on, (list, tuple)) and len(on) > 1 else {}
    names.update(called)
    try:
        a = _asked({"op": op, "root": os.path.abspath(root or "."), **{k.rstrip("_"): _plain(v) for k, v in options.items()}})
        if files and str(a.get("out", "")).endswith(".npz"):
            with np.load(_real(a["out"])) as z:
                a["arrays"] = {k: z[k] for k in z.files}
            if a["out"] != options.get("out"):      # it is gone at once: no name of it
                files.append(a.pop("out"))
        for x in a.get("wrong") or ():
            for f, name in names.items():
                if isinstance(x, dict) and "what" in x:
                    x["what"] = x["what"].replace(f, name)
        return a
    except Wrong as e:
        why = e.why
        for i, f in enumerate(files):
            why = why.replace(f, called.get(f) or ("the mesh" if len(files) == 1 else f"mesh {i} of the ask"))
        raise Wrong(why, e.fix) from None
    finally:
        _gone(files)


def _asked(o):
    try:
        a = _line(o, False)
    except (ConnectionError, FileNotFoundError):        # it rested, or a new one took its place
        if _capped():
            raise Wrong(_capped(), _less()) from None
        a = _line(o, True)
    if str(a.get("ended", "")).startswith("for want of memory") and not _capped():
        # It ran under the limit of another program, which started it: once more, under this one's own.
        a = _line(o, True)
    if not a.get("ok", True):
        e = a.get("error") or {}
        raise Wrong(e.get("message", "it was refused") if isinstance(e, dict) else str(e), e.get("fix") if isinstance(e, dict) else None)
    return a


# A run under a cap of memory: when it is full the kernel kills one of its programs, often relay-art's and not this one, and systemd then ends all of them with a bare "Terminated".
_LESS = "a picture painted some rows at a time, ra.lots(paint, p, n, ..), not whole; smaller pictures, or fewer arrays of yours kept at once; or a larger cap"


def _killed():
    """How many programs of this run were killed for want of memory, and its cap in bytes, or None."""
    try:
        with open("/proc/self/cgroup") as f:
            at = "/sys/fs/cgroup" + next(x[3:].strip() for x in f if x.startswith("0::"))
        with open(at + "/memory.events") as f:
            n = next(int(x.split()[1]) for x in f if x.startswith("oom_kill "))
        with open(at + "/memory.max") as f:
            most = f.read().strip()
        return n, int(most) if most.isdigit() else None
    except (OSError, StopIteration, ValueError):
        return 0, None


_before = _killed()[0]
_doing = [None]             # what was asked of the program just now that takes much, and what makes it less


def _capped():
    """Why this run ends, if memory is why; else None."""
    n, most = _killed()
    return ("ended for want of memory" + (f": it and relay-art together may have {most / 2 ** 30:.3g} GB" if most else "") + (f", and were at {_doing[0][0]}" if _doing[0] else "")) if n > _before else None


def _less():
    return (f"{_doing[0][1]}; " if _doing[0] else "") + _LESS


def _ended(number, frame):
    """Told to end: by the cap, and that is said, with the line it was at; then it ends as it would have."""
    why = _capped()
    if why:
        while frame and frame.f_code.co_filename == __file__ and frame.f_back:
            frame = frame.f_back
        os.write(2, f"relay_art: {why}; at {os.path.basename(frame.f_code.co_filename)}:{frame.f_lineno}. Fix: {_less()}\n".encode() if frame else f"relay_art: {why}. Fix: {_less()}\n".encode())
    signal.signal(number, signal.SIG_DFL)
    os.kill(os.getpid(), number)


if threading.current_thread() is threading.main_thread() and signal.getsignal(signal.SIGTERM) == signal.SIG_DFL:
    signal.signal(signal.SIGTERM, _ended)


def _plain(x):
    if isinstance(x, np.ndarray):
        return x.tolist()
    if isinstance(x, np.generic):
        return x.item()
    if isinstance(x, dict):
        return {k: _plain(v) for k, v in x.items()}
    return [_plain(v) for v in x] if isinstance(x, (list, tuple)) else x


_heard, _tries = set(), {}
_alive = weakref.WeakSet()       # the meshes there are: a carve asked at the points of one can say what it is too coarse for


_places_of, _texts = {}, {}      # of each thing said: from where in the maker's code; and the words themselves, which one mesh hands on to the next


def _whence():
    """Who of the maker's code asked for what is at work now: the call's name, "wall.py:12 < make.py:40, Stone" (the line that called, those that called that, the material), or "" where that is nobody's."""
    frame, own, at = sys._getframe(1), None, []
    while frame and len(at) < 3:
        file = frame.f_code.co_filename
        if file == __file__:
            if not at:
                own = frame
        elif not file.startswith((_PYTHON, "<frozen")) and "site-packages" not in file and "dist-packages" not in file:
            x = f"{os.path.basename(file)}:{frame.f_lineno}"
            at += [] if x in at else [x]
        frame = frame.f_back
    if not at or own is None:
        return "", ""
    has = own.f_locals
    mats = [has["mat"]] if isinstance(has.get("mat"), str) else getattr(has.get("self"), "mats", None) if isinstance(has.get("self"), Mesh) else None
    mats = [x for x in mats or () if isinstance(x, str)]
    return own.f_code.co_name, " < ".join(at) + (", " + ", ".join(mats[:2]) + (" .." if len(mats) > 2 else "") if mats and mats != ["Body"] else "")


_PYTHON = os.path.dirname(os.__file__) + os.sep


def _say(x):
    """One remark on the screen, with the line of the maker's code it is about: with thirty parts in one run nobody knows else which is meant."""
    at = _whence()[1]
    print(f"relay_art{', ' if at else ''}{at}: {_short(str(x))}", file=sys.stderr, flush=True)


def _shown(told):
    """What is wrong with what a job made, on the screen the first time it is so; it stands in told["wrong"] every time. Made by another line, or of another stuff, it is said of that too;
    not of what is only looked at again, nor of what a mesh has from the one it was made of."""
    for x in told.get("wrong", ()):
        x = f"{x['what']} (point {x['point']})" if isinstance(x, dict) else x
        by, at = _whence()
        new = x not in _heard
        if not new and x in _places_of and at not in _places_of[x] and _texts.get(id(x)) is not x and by not in ("look", "view", "write", "check", "render", "bake", "done"):
            new = True
        _texts[id(x)] = x
        if new:
            _heard.add(x)
            _places_of.setdefault(x, set()).add(at)
            _say(x)
    return told


def _drawn_out(v, f, uv):
    """Where cloth is far longer, or shorter, than its place in the picture, in words with the point, or None. Each piece of the picture by its own usual measure each way."""
    e, d = _f64(v)[f], _f64(uv)
    e, d = e[:, 1:] - e[:, :1], d[:, 1:] - d[:, :1]
    turn = d[:, 0, 0] * d[:, 1, 1] - d[:, 0, 1] * d[:, 1, 0]
    ok = np.abs(turn) > 1e-14
    if ok.mean() < .5:
        return None
    turn = np.where(ok, turn, 1)[:, None]
    a = (e[:, 0] * d[:, 1, 1:] - e[:, 1] * d[:, 0, 1:]) / turn          # metres for one of u, and of v
    b = (e[:, 1] * d[:, 0, :1] - e[:, 0] * d[:, 1, :1]) / turn
    area = np.where(ok, np.linalg.norm(np.cross(e[:, 0], e[:, 1]), axis=1), 0)
    if not area.sum() > 0:
        return None
    # A piece: triangles that share a side in the picture.
    at = np.unique(np.c_[f.reshape(-1), np.round(_f64(uv).reshape(-1, 2) / max(np.ptp(uv), 1e-9) * 1e5)], axis=0, return_inverse=True)[1].reshape(-1, 3)
    no = np.arange(at.max() + 1)
    while True:
        low = no[at].min(1)
        new = no.copy()
        np.minimum.at(new, no[at].reshape(-1), np.repeat(low, 3))
        new = new[new]
        if (new == no).all():
            break
        no = new
    piece = np.unique(no[at[:, 0]], return_inverse=True)[1].reshape(-1)
    p, q = np.linalg.norm(a, axis=1), np.linalg.norm(b, axis=1)
    usual = np.ones((piece.max() + 1, 2))
    for i in np.flatnonzero(np.bincount(piece, area) > .02 * area.sum()):
        on = np.flatnonzero((piece == i) & ok)
        for k, x in enumerate((p, q)):
            by = on[np.argsort(x[on])]
            usual[i, k] = max(x[by[np.searchsorted(np.cumsum(area[by]), area[by].sum() / 2)]], 1e-12)
    big = ok & (np.bincount(piece, area)[piece] > .02 * area.sum())
    a, b = a / usual[piece, :1], b / usual[piece, 1:]
    x, y, z = (np.einsum("ij,ij->i", *k) for k in ((a, a), (b, b), (a, b)))
    root = np.sqrt(((x - y) / 2) ** 2 + z ** 2)
    long_, short = np.sqrt((x + y) / 2 + root), np.sqrt(np.maximum((x + y) / 2 - root, 0))
    for by, is_, least, says in ((long_, long_ > 1.4, .05, "{:.1f} times as long for its uv as the rest is, over {:.0f} % of it: a weave drawn by uv comes out as much coarser there"),
                                 (-short, short < .5, .12, "{:.2f} times as long for its uv as the rest is, over {:.0f} % of it: a weave drawn by uv comes out as much finer there")):
        is_ &= big
        if area[is_].sum() > least * area.sum():
            on = np.flatnonzero(is_)[np.argsort(by[is_])]
            t = on[np.searchsorted(np.cumsum(area[on]), .9 * area[on].sum())]       # what most of it stays under, not the worst sliver
            return {"what": f"at {[round(float(x), 3) for x in v[f[t]].mean(0)]} the cloth is {says.format(abs(by[t]), 100 * area[is_].sum() / area.sum())}. Fix: rest= the uv in metres cuts it by them, or unwrap() it as it lies now", "point": int(f[t, 0])}
    return None


def _break(x, y, rim, of, seed, rough, old, many):
    """How high a break stands over its plane, all in how thick the thing is there (half of it): at the places (x, y) of a square of many x many over a section whose edge lies
    at `rim` that way. And 0..1, how far each of them lies in what is inside: a horn's bone, a tooth's dentine, a bone's spongy part."""
    rg = np.random.default_rng(seed)
    far, turn = np.hypot(x, y), np.arctan2(y, x)
    cell = float(np.abs(y[1] - y[0]))
    u = np.minimum(far / rim, 1)                                            # 0 in the middle, 1 at the edge, and past that as at the edge
    x, y = u * rim * np.cos(turn), u * rim * np.sin(turn)
    lean = rg.uniform(0, 2 * np.pi)
    s, t = x * np.cos(lean) + y * np.sin(lean), y * np.cos(lean) - x * np.sin(lean)
    round_ = np.stack([np.cos(turn), np.sin(turn)])
    new = 1 - old

    def n(size, k, octaves=1, a=x, b=y):
        size = size if np.ndim(size) else (size, size)
        return _f64(noise(np.float32(np.stack([a / size[0], b / size[1], np.full(len(a), 7.3 * k + seed)], 1)), 1., octaves=octaves, seed=seed * 31 + k))

    def step(a, b, v):
        v = np.clip((v - a) / (b - a), 0, 1)
        return v * v * (3 - 2 * v)

    def along(size, k):                                                     # goes by the way round alone
        return n(size, k, 2, round_[0], round_[1])

    def off(a):                                                             # how far round from there, in radians
        return np.angle(np.exp(1j * (turn - a)))

    def worn(h, much):                                                      # evened as far as that
        turns = int(round((much / cell) ** 2 * 2))
        h = h.reshape(many, many)
        for _ in range(min(turns, 400)):
            h = np.pad(h, 1, "edge")
            h = (h[:-2] + 2 * h[1:-1] + h[2:]) / 4
            h = (h[:, :-2] + 2 * h[:, 1:-1] + h[:, 2:]) / 4
        return h.reshape(-1)
    if of in ("horn", "claw"):
        # Blunt: a shell that gave way in a few low steps, its edge torn short, round a rough core of bone that lies a little lower.
        less = .6 if of == "claw" else 1
        edge = (.56 if of == "horn" else .36) + .07 * along(.5, 1) + .03 * n(.16, 2, 2)
        core = step(edge + .025, edge - .025, u)
        fibre = n(.035, 3, 2)
        h = .16 * s + .10 * n(.8, 4, 2)
        for i in range(3):                                                  # steps across it
            a = rg.uniform(0, 2 * np.pi)
            q = x * np.cos(a) + y * np.sin(a) + .16 * n(.45, 50 + i, 2) + .02 * fibre - rg.uniform(.05, .6)
            h = h + rg.uniform(.07, .16) * rg.choice([-1, 1]) * step(-.02, .02, q) * (1 - .6 * core)
        shell = np.zeros(len(x))
        for i in range(2):                                                  # the layers of the shell end at heights of their own
            q = u - (edge + (1 - edge) * (.34 + .33 * i)) + .05 * n(.3, 60 + i, 2)
            shell = shell + step(-.012, .012, q) * (.02 + .17 * n(.6, 62 + i) + .06 * np.round(2.5 * n(.28, 64 + i, 2)) / 2.5)
        shell = shell + new * (.035 * fibre + .025 * along(.06, 5) * step(.75, 1, u)) + .02 * n(.12, 6, 2)
        near, _, which = cells(np.float32(np.stack([x + .02 * n(.06, 12), y + .02 * n(.06, 13), np.full(len(x), .37 * seed)], 1)), .085)
        bone = -.08 + .06 * n(.35, 7, 2) + .03 * n(.1, 8, 2) + .02 * n(.035, 10) - .09 * step(.42, .22, near / (.35 + .9 * which)) * step(.25, .4, which)
        h = h + shell * (1 - core) + bone * core
        h = h - .10 * np.exp(-((u - edge - .02) / .025) ** 2) * step(-.1, .25, along(.7, 11))      # where the shell came off the bone
        for i in range(3):                                                  # a flake left standing, one that went
            a, wide, in_ = rg.uniform(0, 2 * np.pi), rg.uniform(.16, .34), rg.uniform(.80, .9)
            q = 1 - (np.abs(off(a)) / wide) ** 1.5 + .25 * fibre
            h = h + less * (1 - .85 * old) * rg.uniform(.12, .32) * np.clip(q, 0, 1) * step(in_ - .015, in_ + .015, u + .02 * n(.2, 70 + i))
            a, wide, in_ = rg.uniform(0, 2 * np.pi), rg.uniform(.22, .5), rg.uniform(.78, .92)
            q = 1 - (np.abs(off(a)) / wide) ** 2 + .12 * fibre
            h = h - less * (1 - .5 * old) * rg.uniform(.2, .55) * np.clip(q, 0, 1) * step(in_ - .02, in_ + .02, u + .03 * n(.2, 80 + i))
        cracks, deep, wide, blunt = (5, 1.3, .022, .34) if of == "horn" else (3, .9, .018, .34)
    elif of == "tooth":
        # A shell: smooth, hollow towards one side, with faint ripples round where the blow fell, sharp at its edge.
        blow = np.hypot(s - 1.15, t - .2 * rg.normal())
        h = -.55 * s + .34 * s * s - .18 * t * t + .07 * n(.9, 1, 2) + .016 * np.sin(blow * 19 + 2 * n(.6, 2)) * step(1.9, .5, blow) + .005 * n(.06, 3, 2) * new
        edge = .895 + .035 * along(.7, 6)
        core = step(edge + .012, edge - .012, u)
        h = h - .045 * core - .07 * step(.11, .05, np.hypot(x - .04, (y + .03) * .7) * (1 + .5 * n(.15, 5)))      # the hard coat stands over what is under it; the nerve
        h = h - .13 * step(.02, -.02, s + .62 + .2 * n(.4, 4))                # the lip at its far side, where it let go
        for i in range(3):                                                  # chips out of the edge
            a, wide = rg.uniform(0, 2 * np.pi), rg.uniform(.1, .28)
            h = h - rg.uniform(.08, .25) * np.clip(1 - (off(a) / wide) ** 2 - ((1 - u) / .16) ** 2, 0, 1) ** .7
        cracks, deep, wide, blunt = 3, .7, .011, .30
    else:
        # A hard wall broken in long slants and points, round a honeycomb that lies deeper.
        edge = .72 + .05 * along(.5, 5) + .02 * n(.15, 11)
        core = step(edge + .02, edge - .02, u)
        slant = .6 * np.sin(turn - lean) + .35 * n(.9, 1, 1, round_[0], round_[1]) + .03 * along(.12, 14)
        for i in range(3):                                                  # points: up slowly, down at once
            a, wide = rg.uniform(0, 2 * np.pi), rg.uniform(.35, .8)
            q = off(a) * rg.choice([-1, 1]) / wide
            slant = slant + rg.uniform(.15, .45) * np.where(q > 0, np.clip(1 - q, 0, 1), step(-.10, 0, q))
        wall = slant + .5 * (1 - u) * n(.8, 15, 1, round_[0], round_[1]) + .022 * n(.12, 3, 2) + .012 * n(.045, 4)
        near, _, _ = cells(np.float32(np.stack([x, y, np.full(len(x), .37 * seed)], 1)), .07)
        near2, next2, _ = cells(np.float32(np.stack([x + .03 * n(.1, 12), y + .03 * n(.1, 13), np.full(len(x), .11 * seed)], 1)), .13)
        comb = .45 * slant - .22 + .10 * n(.4, 6, 2) + .03 * n(.09, 7) - .17 * step(.10, .34, next2 - near2 + .12 * n(.1, 8)) - .04 * step(.5, .2, near)
        h = wall * (1 - core) + np.minimum(comb, .45 * slant - .20 + .08 * n(.4, 6, 2)) * core
        cracks, deep, wide, blunt = 4, 1.4, .02, .3
    for i in range(cracks):                                                 # down from the rim along the thing, and a little way in
        a, long_, in_ = rg.uniform(0, 2 * np.pi), rg.uniform(.35, 1), rg.uniform(.12, .5)
        q = np.abs(off(a) - .08 * n(.16, 30 + i)) * u
        open_ = wide * (.5 + .5 * long_) * step(1 - in_, 1, u)
        h = h - deep * long_ * (1 - .4 * old) * np.clip(1 - q / np.maximum(open_, 1e-9), 0, 1) * step(1 - in_, 1, u)
    h = h * rough
    if old > 0:
        # Rubbed for years: what stands goes first, and the edge goes round.
        h = worn(np.minimum(h, worn(h, .22 * old) + .10 * new + .02), .05 * old)
        w = np.clip((u - .5) / .5, 0, 1)
        h = h - blunt * old * (1 - np.sqrt(np.maximum(1 - w * w, 0)))
        if of != "tooth":                                                   # dry, and it has begun to flake
            h = h + old * (.016 * n(.11, 90, 3) + .009 * n(.03, 91, 2) - .02 * step(.3, .5, n(.13, 92, 2)))
    return h, core


def _begins_again(x, of, others=()):
    """Where a number runs round and begins again, 0 beside 1, and across it a triangle would run back through all between: by column of x, those triangles, which of their corners are
    past the end, and the whole turn. Not one that only jumps, as a mask or the planks of a floor do: on both sides it goes on growing the same way, and what it falls by is one and the
    same all along."""
    v, f = _f64(of.v), of.f
    beside = [b for y in (x, *others) for b in _f64(y.reshape(len(y), -1)).T]
    all_ = []
    for k, a in enumerate(_f64(x.reshape(len(x), -1)).T):
        # A cosine with its sine beside it is a whole turn told right, and where it leaps, as at the middle of a tube's end, no other numbers would do better.
        if np.abs(a).max(initial=0) < 1.001 and any((np.abs(a * a + b * b - 1) < 1e-3).mean() > .9 and np.ptp(b) > .5 for b in beside):
            continue
        c = a[f]
        wide = c.max(1) - c.min(1)
        some = wide[wide > 1e-6 * max(np.ptp(a), 1e-30)]
        if len(some) < 40:
            continue
        on = np.flatnonzero(wide > max(5 * np.median(some), .02 * np.ptp(a)))
        if not 8 <= len(on) < .2 * len(f):
            continue
        # How it grows by a metre at the points of these, on either side, from the triangles beside that do not leap.
        near = np.zeros(len(v), bool)
        near[f[on]] = True
        leaps = np.zeros(len(f), bool)
        leaps[on] = True
        by = np.flatnonzero(near[f].any(1) & ~leaps)
        p, q = v[f[by]], c[by]
        e1, e2, d1, d2 = p[:, 1] - p[:, 0], p[:, 2] - p[:, 0], q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]
        n = np.cross(e1, e2)
        nn = np.maximum((n * n).sum(1), 1e-30)[:, None]
        way = (np.cross(e2, n) * d1[:, None] + np.cross(n, e1) * d2[:, None]) / nn
        area = np.sqrt(nn)
        g, much = np.zeros((len(v), 3)), np.zeros((len(v), 1))
        for i in range(3):
            np.add.at(g, f[by, i], way * area)
            np.add.at(much, f[by, i], area)
        g /= np.maximum(much, 1e-30)
        up = c[on] > (c[on].max(1) + c[on].min(1))[:, None] / 2

        def middle(w, x):
            return (x * w[..., None]).sum(1) / np.maximum(w.sum(1), 1e-30)[:, None]
        has = much[f[on], 0] > 0
        hi, lo = middle(up & has, g[f[on]]), middle(~up & has, g[f[on]])
        step = middle(~up, v[f[on]]) - middle(up, v[f[on]])
        on_, fall = ((hi + lo) / 2 * step).sum(1), middle(up, c[on][..., None])[:, 0] - middle(~up, c[on][..., None])[:, 0]
        both = np.linalg.norm(hi, axis=1) * np.linalg.norm(lo, axis=1)
        good = ((hi * lo).sum(1) > .7 * both) & (both > 0) & (on_ > 1e-3 * fall) & (on_ < .34 * fall)
        turn = np.log(np.maximum(fall + on_, 1e-30))
        # Several things may lie in one mesh, each with a turn of its own: the one with the longest seam first.
        left = np.ones(len(on), bool)
        while (good & left).sum() >= 8:
            best = max((np.abs(turn - t) < .03 for t in np.unique(np.round(turn[good & left] / .02)) * .02), key=lambda one: (one & good & left).sum())
            if (best & good & left).sum() < 8:
                break
            this = best & good & left
            left &= ~best
            if this.sum() >= .7 * best.sum():
                one = np.exp(np.median(turn[this]))
                all_.append((k, on[this], ~up[this], next((x for x in (1, 2 * np.pi, 360) if abs(one / x - 1) < .003), one)))
    return all_


def _led_over(of, kept, loose, sharp):
    """Numbers by point that begin again, led on over that seam: the corners past it become points of their own, a turn further. The mesh, all its numbers, and by name what a picture of
    them is brought back by: for each column its number, and by point from where on and by how much."""
    back = {}
    for name in loose:
        found = _begins_again(kept[name], of, [x for n, x in kept.items() if n != name])
        if not found:
            continue
        n = of.n if of.n is not None else of.normals(sharp).n
        x, f, many = kept[name].reshape(len(of.v), -1), of.f.copy(), len(of.v)
        part, back[name] = _pieces(of.f, many), {}
        for k in sorted({a[0] for a in found}):
            top, turn, seams = np.full(many, 1e29, np.float32), np.zeros(many, np.float32), {}
            for _, t, _, whole in (a for a in found if a[0] == k):
                for p in np.unique(part[of.f[t, 0]]).tolist():
                    seams.setdefault(p, set()).add(whole)
            # Of a loose piece that goes round once: what is a turn over its first number is that again. One that winds on, or by several turns, stays as it comes.
            for p, wholes in seams.items():
                is_, whole = part == p, min(wholes)
                if len(wholes) == 1 and np.ptp(x[is_, k]) <= 1.01 * whole:
                    top[is_], turn[is_] = x[is_, k].min() + whole, whole
            back[name][k] = top, turn
        at, more = np.arange(many), np.zeros(x.shape, np.float32)
        for k, t, past, whole in found:
            g = f[t]
            own, to = np.unique(g[past], return_inverse=True)
            g[past] = len(at) + to.reshape(-1)
            f[t] = g
            plus = more[own]
            plus[:, k] += whole
            at, more = np.concatenate([at, at[own]]), np.concatenate([more, plus])
        of = of.copy(v=of.v[at], f=f, n=n, c=None if of.c is None else of.c[at], uv=of.uv, bones=None, joints=None, weights=None, shapes={})
        kept = {m: y[at] for m, y in kept.items()}
        kept[name] = (kept[name].reshape(more.shape) + more).reshape(kept[name].shape)
        back = {m: {k: (a[at], b[at]) if len(a) == many else (a, b) for k, (a, b) in y.items()} for m, y in back.items()}
    return of, kept, back


def _offs(told):
    """Where a thing leaves its photograph, in outline and in fine marks, on the screen: each line once."""
    for x in [*told.get("off", ()), *([told["marks"]] if told.get("marks") else ())]:
        if x not in _heard:
            _heard.add(x)
            _say(f"beside the photo: {x}")


_many = 0


def _path(end, before=""):
    """A name of a file that is there for one call."""
    global _many
    d = os.path.join(root or ".", _FOLDER)
    os.makedirs(d, exist_ok=True)
    if not _many:
        for n in os.listdir(d):                         # what a program that was killed left
            try:
                if time.time() - os.path.getmtime(os.path.join(d, n)) > 86400:
                    os.unlink(os.path.join(d, n))
            except OSError:
                pass
    _many += 1
    return f"{_FOLDER}/{before}in{os.getpid()}-{threading.get_ident() % 10**6}-{_many}{end}"


def _real(rel):
    return os.path.join(root or ".", rel)


def _gone(files):
    for f in files:
        try:
            os.unlink(_real(f))
        except OSError:
            pass


def _ungroomed(stem):
    """The hairs beside a .glb go when it is written without any: pictures of it and an engine would show those of before. Not those that a maker's own code put there."""
    if stem.startswith(_FOLDER + "/"):
        return _gone([stem + "_Groom.abc", stem + "_Groom.json"])
    try:
        with open(_real(stem + "_Groom.json")) as f:
            of = json.load(f)["groups"]
        if of and all(g.get("own") is True for g in of):
            _gone([stem + "_Groom.abc", stem + "_Groom.json"])
    except (OSError, ValueError, KeyError, TypeError, AttributeError):
        pass


def _forgotten(stem):
    """What the program keeps of a file, cameras and versions, once that file was there for one call."""
    for d in (_real(".relay-art/look"), _real(".relay-art/snap")):
        for x in os.listdir(d) if os.path.isdir(d) else ():
            if stem + "_glb" in x:
                shutil.rmtree(os.path.join(d, x), ignore_errors=True)
                _gone([os.path.join(os.path.abspath(d), x)])


def _sheets(told, stem=None):
    """The two pictures to judge it by, all of it and its nearest places, where they are found again after a file `stem` that was there for one call; and a line that they are there."""
    for k in ("whole", "nearest") if "whole" in told else ():
        if stem is not None:
            was, told[k] = told[k], f".relay-art/look/SM_Mesh-{'whole' if k == 'whole' else 'near'}.png"
            os.replace(_real(was), _real(told[k]))
    if "whole" in told and (x := f"not judged by any check: {told['unjudged']}: {told['whole']} {told['nearest']}") not in _heard:
        _heard.add(x)
        print("relay_art:", x, file=sys.stderr, flush=True)
        if "no paint yet" in x:
            _form_said()
    if "stranger" in told:          # the program says it once
        told["stranger"] = told["stranger"].replace("look with words=", "m.look(words=").replace('used" makes', 'used") makes')
        print("relay_art:", told["stranger"], file=sys.stderr, flush=True)


def _form_said():
    """Whether that the form is to be judged was said in this folder already, in the last hours; from now on it was."""
    at = _real(".relay-art/form-said")
    try:
        was = time.time() - os.path.getmtime(at) < 8 * 3600
        os.makedirs(os.path.dirname(at), exist_ok=True)
        if not was:
            os.utime(at)
        return was
    except FileNotFoundError:
        open(at, "w").close()
        return False


def _unjudged(m, mats):
    """Names the two sheets while the form is cheap to change: once, at the first file or look of a thing that has no picture on it. At check(), when all is painted, it comes too late."""
    def paint(x):
        return np.ndim(x) >= 2 or isinstance(x, (str, os.PathLike)) and "." in os.fspath(x)
    worn = {n: {**m.looks.get(n, {}), **((mats or {}).get(n) or {})} for n in m.mats}
    if len(m.f) >= 4000 and m.c is None and not any(paint(x) for w in worn.values() for x in w.values()) and not _form_said():
        print("relay_art: it has no paint yet, now its form is cheap to change: whole, near = m.look(sheets=[4, .5]) shows all of it as a stranger sees it, and its eight nearest places. Look at both", file=sys.stderr, flush=True)


def _leans(normal):
    """A normal picture as a look takes it: none where it leans nowhere, for that does nothing and costs as much as another."""
    x = normal[..., :3].reshape(-1, 3)
    return {"normal": normal} if (x.max(0).astype(int) - x.min(0) > 3).any() else {}


def _well_within(m, gone, through, far=.02):
    """Of the triangles that nobody sees, those to leave out: not the nearest 20 mm to what is seen, or one looks in at the rim; no teeth and needles at it. What comes through is out whatever lies by it."""
    one = np.unique(m.v, axis=0, return_inverse=True)[1].reshape(-1)
    f = one[m.f]
    n = int(one.max(initial=-1)) + 1
    at = np.zeros((n, 3))
    at[one] = m.v
    e = np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]])
    long, off = np.linalg.norm(at[e[:, 0]] - at[e[:, 1]], axis=1), np.full(n, np.inf)
    off[f[~gone]] = 0
    for _ in range(200):
        was = off.copy()
        np.minimum.at(off, e[:, 0], was[e[:, 1]] + long)
        np.minimum.at(off, e[:, 1], was[e[:, 0]] + long)
        if not (off < np.where(was < far, was, np.inf)).any():
            break
    deep = np.zeros(n, bool)
    deep[one[through]] = True
    unseen, gone = gone, gone & ((off[f] > far).any(1) | deep[f].any(1))
    _, side = np.unique(np.sort(e, 1), axis=0, return_inverse=True)
    side = side.reshape(3, -1).T
    for _ in range(4):          # a notch of one triangle is filled, a tooth of one is taken off
        kept = np.bincount(side[~gone].reshape(-1), minlength=side.max(initial=-1) + 1)
        by = (kept[side] - ~gone[:, None] > 0).sum(1)
        next_ = np.where(gone, (by < 2) | deep[f].any(1), unseen & (by < 2))
        if (next_ == gone).all():
            break
        gone = next_
    return gone


def _job(do, files, **options):
    """One job of the door: `files` are dicts of arrays. What it answers, its arrays among them."""
    names = []
    try:
        for a in files:
            names.append(_path(".npz"))
            np.savez(_real(names[-1]), **a)
        if do in ("bake", "unwrap", "fewer"):
            _less_held()
        many = max((len(a["f"]) for a in files if "f" in a), default=0)
        if do in ("bake", "unwrap", "fewer") and many > 1e6:
            _doing[0] = f"{do}() of {many / 1e6:.2g} million triangles" + (f", pictures of {options['size']}" if do == "bake" else ""), "fewer(tris=) of the heavy mesh first" if do == "bake" else "a wider cell, or piece by piece"
        try:
            a = ask("door", do=do, of=names, **{k: v for k, v in options.items() if v is not None})
        except Wrong as e:
            why = e.why
            for i in reversed(range(len(files))):
                why = why.replace(f"m{i} ", "the mesh " if len(files) == 1 else "the mesh itself " if i == 0 else f"mesh {i + 1} of the call ")
            raise Wrong(why, e.fix) from None
        if "out" in a:
            names.append(a["out"])
            if a["out"].endswith(".glb"):
                a["mesh"] = _read(a["out"], False)
            else:
                with np.load(_real(a["out"])) as z:
                    a["arrays"] = {k: z[k] for k in z.files}
        return a
    finally:
        _doing[0] = None
        _gone(names)


# ---- what is said to a recipe's own calls
class npz:
    """Arrays for a call that reads a .npz by its path: m.comb("fur", skin=ra.npz(v=m.v, f=m.f, length=.., lie=..))."""
    def __init__(self, **arrays):
        self.arrays = {k: np.asarray(a) for k, a in arrays.items()}


class _Said:
    """Words of a recipe with meshes among them: what ra.tex gives, to be handed to a call."""
    def __init__(self, *parts):
        self._p = parts

    def __call__(self, *a, **k):
        return _Said(*self._p, *_args(a, k))

    def __getattr__(self, name):
        if name.startswith("_"):
            raise AttributeError(name)
        return _Said(*self._p, "." + name)

    def _with(self, how, x, turned=False):
        a, b = _words(self), _words(x)
        return _Said("(", *(b if turned else a), how, *(a if turned else b), ")")

    def __add__(self, x): return self._with(" + ", x)
    def __radd__(self, x): return self._with(" + ", x, True)
    def __sub__(self, x): return self._with(" - ", x)
    def __rsub__(self, x): return self._with(" - ", x, True)
    def __mul__(self, x): return self._with(" * ", x)
    def __rmul__(self, x): return self._with(" * ", x, True)
    def __truediv__(self, x): return self._with(" / ", x)
    def __neg__(self): return _Said("(-", *_words(self), ")")
    def __or__(self, x): return self._with(" | ", x)


def _words(x):
    if isinstance(x, _Said):
        return list(x._p)
    if isinstance(x, (Mesh, npz)):
        return [x]
    if isinstance(x, np.generic):
        x = x.item()
    if x is None or isinstance(x, (bool, int)):
        return [repr(x)]
    if isinstance(x, float):
        if not np.isfinite(x):
            raise Wrong(f"{x} is among what the call is given")
        return [repr(x)]
    if isinstance(x, str):
        return [json.dumps(x, ensure_ascii=False)]
    if isinstance(x, np.ndarray):
        if x.size and not np.isfinite(x).all():
            raise Wrong(f"an array handed to the call has {x[~np.isfinite(x)][0]} at {tuple(int(i) for i in np.argwhere(~np.isfinite(x))[0])}")
        return [repr(x.tolist())]
    if isinstance(x, dict):
        return ["{", *(w for k, v in x.items() for w in (*_words(k), ": ", *_words(v), ", ")), "}"]
    if isinstance(x, (list, tuple)):
        o = [w for v in x for w in (*_words(v), ", ")]
        return ["[", *o, "]"] if isinstance(x, list) else ["(", *o, ")"]
    if callable(x):
        # One of a share of the way, such as how thick a tube is, goes over as its numbers at 129 places.
        try:
            at = [float(x(i / 128)) for i in range(129)]
        except Exception as e:
            raise Wrong(f"a function of yours goes over only where it makes a number of one, 0 to 1 ({e})", "give the points or numbers it makes, or its words: ra.said(\"lambda u, v: (u, v, 0)\")") from None
        return ["(lambda t: (lambda x, n: n[int(x)] + (n[min(int(x) + 1, 128)] - n[int(x)]) * (x - int(x)))(max(0, min(t, 1)) * 128, ", *_words(at), "))"]
    raise Wrong(f"a {type(x).__name__} cannot be handed over: numbers, words, lists, arrays, meshes, ra.tex")


def _args(a, k):
    return ["(", *(w for x in a for w in (*_words(x), ", ")), *(w for n, x in k.items() for w in (n.rstrip("_") + "=", *_words(x), ", ")), ")"]


def _make(parts, mat, keep, whole):
    """Runs a line. `keep`: what it makes is made of the meshes in it, and has their stuffs, colours and bones; `whole`: the line itself adds to the asset."""
    held, files, named, text = [], [], {}, ""
    for p in parts:
        if isinstance(p, Mesh):
            at = next((i for i, m in enumerate(held) if m is p), len(held))
            if at == len(held):
                held.append(p)
            text += f"m{at}"
        elif isinstance(p, npz):
            named[_path(".npz")] = p
            text += json.dumps(next(reversed(named)))
        else:
            text += p
    try:
        for name, p in named.items():
            np.savez(_real(name), **p.arrays)
        # done() is where strands, leaves and the like get their stuff.
        end = "" if ".done(" in text else "\na.done(full=True, collide=\"none\", ao=0)"
        a = _job("make", [m._arrays() for m in held], say=(text if whole else f"a.add({text}, {json.dumps(mat)})" if mat else f"p = {text}\na.add(p, \"Body\") if type(p) in (\"solid\", \"edit\") else a.add(p)") + end, slim=".fewer(" in text, whence=bool(keep and held))
    finally:
        _gone(named)
    if "mesh" in a:
        return a["mesh"]
    if whole and "a.add(m" in text and (has := next((m for m in held if m.bones is not None or m.shapes), None)) is not None:
        _shown({"wrong": [f"a.add(): {', '.join(has.mats)} has bones or shapes, and what an asset's call gives has none. Fix: rig() and m.shapes after it"]})
    return _made(a, parts, held, mat, keep, whole)


def _made(a, parts, held, mat, keep, whole):
    g = a["arrays"]
    o = Mesh(g["v"], g["f"], mat=g["mat"].reshape(-1).astype(np.int64), mats=a.get("mats", ["Body"]), _sure=True)
    flat = parts and isinstance(parts[0], str) and parts[0].startswith("cloth.")
    if "uv" in g and (flat or whole or (keep and held and (all(m.uv is not None for m in held) or any(np.ndim(x) > 1 for m in held for l in m.looks.values() for x in l.values())))):
        o.uv = g["uv"]
    if "n" in g:                                                     # a rope's, smooth over what would be an edge of 50 degrees
        o.n = g["n"]
    if a.get("wrong"):
        o.told = _shown({"wrong": a["wrong"]})
    if keep and len(held) == 1 and any(isinstance(x, str) and ".fewer(" in x for x in parts):
        o.__dict__["_came"] = g["from"].reshape(-1)
    if keep and held:
        o._from(held, g["from"].reshape(-1), g["pfrom"].reshape(-1), g["pshare"], mat, (g["pby"].reshape(-1), g["lies"]) if "lies" in g else None, next((x.strip(".()") for x in parts if isinstance(x, str) and x.strip(".()")), ""))
    return o


# What a mesh keeps under another name than elsewhere.
_KEPT = {"vertices": "v", "verts": "v", "points": "v", "positions": "v", "faces": "f", "triangles": "f", "tris": "f", "uvs": "uv", "colors": "c", "colours": "c", "vertex_colors": "c", "color": "c", "materials": "mats", "material": "mat"}
_ALSO = {"cylinder": "cyl", "sphere": "ball", "cube": "box", "plane": "rect", "pipe": "tube", "revolve": "lathe", "union": "join", "subtract": "cut", "difference": "cut", "intersect": "keep"}
# What a modelling program calls it that every maker has learnt from: Blender's words for what a mesh can do here under another name.
_LEARNT = {"shrinkwrap": "m.wrap(on, offset=.001)", "solidify": "m.thicken(.002)", "subsurf": "m.dense(.01).smooth(.02)", "multires": "m.dense(.005)", "voxel_remesh": "m.remesh(voxel=.01)", "skin": "m.remesh(voxel=.01), or ra.one_skin({name: mesh})",
           "boolean": "m.cut(b), m.join(b) or m.keep(b)", "bisect": "m.cut(half)", "weld": "m.edit().weld(.0001).done()", "merge_by_distance": "m.edit().weld(.0001).done()", "remove_doubles": "m.edit().weld(.0001).done()", "dissolve": "m.fewer(error=.0001)",
           "cloth": "m.settled(on=[..], pin=..): this mesh as cloth, fallen", "cloth_sim": "m.settled(on=[..], pin=..): this mesh as cloth, fallen", "simulate": "m.settled(on=[..], pin=..): this mesh as cloth, fallen", "drape": "m.settled(on=[..], pin=..): this mesh as cloth, fallen",
           "hang": "m.settled(on=[..], pin=..): this mesh as cloth, fallen", "hair": 'm.strands("hair", length=..)', "fur": 'm.strands("fur", length=..)', "particles": 'm.strands("fur", length=..)', "smart_project": "m.unwrap(2048)", "smart_uv_project": "m.unwrap(2048)",
           "shade_smooth": "m.normals(sharp=50)", "auto_smooth": "m.normals(sharp=50)", "curve_deform": "m.follow(path)", "simple_deform": "m.bend(40), m.twist(40) or m.taper(.5)", "inflate": "m.offset(.002)", "triangulate": "nothing: m.f is triangles"}


def _missing(who, name, own=()):
    """The refusal of a call that is not there, or None: it is, or this file was not written by the program, which knows them."""
    known = _CALLS.get(who, "").split()
    if not known or name in known:
        return None
    at, call = {"m": ("a mesh", "m."), "edit": ("edit()", ".")}.get(who, (f"ra.{who}", f"ra.{who}."))
    if who == "m" and name in _KEPT:
        fix = f"m.{_KEPT[name]}"
    elif who == "m" and name in _LEARNT:
        fix = _LEARNT[name]
    elif (fix := _MEANT[who].get(name)) and who == "m":
        fix = re.sub(r"\bs\.", "m.", re.sub(r"\bs\b(?=[ :,)])", "m", fix))
    elif not fix:
        near = [_ALSO[name]] if _ALSO.get(name) in known else difflib.get_close_matches(name, [*own, *known, *(_KEPT if who == "m" else ())], 1, .7)
        fix = f"{call}{_KEPT.get(near[0], near[0]) if who == 'm' else near[0]}" if near else f"dir({'m' if who == 'm' else at}) lists all there is" if who != "edit" else 'spec("edit") lists all there is'
    return _NoCall(f"{at} has no {name}", fix)


class _Space:
    def __init__(self, name, how):
        self._n, self._how = name, how

    def __dir__(self):
        return _CALLS.get("asset" if self._how == "asset" else self._n, "").split()

    def __getattr__(self, call):
        if call.startswith("_"):
            raise AttributeError(call)
        if no := _missing("asset" if self._how == "asset" else self._n, call):
            raise no
        if self._how == "words":
            return _Said(f"{self._n}.{call}")

        def run(*a, **k):
            mat = k.pop("mat", None) if self._how != "asset" else None
            return _make([f"{self._n}.{call}", *_args(a, k)], mat, self._how == "solid", self._how == "asset")
        run.__name__ = call
        return run


solid, cloth, forge, world = _Space("solid", "solid"), _Space("cloth", "new"), _Space("forge", "new"), _Space("world", "new")
tex, asset = _Space("tex", "words"), _Space("a", "asset")


def said(words):
    """Words of a recipe as they are, where a call wants what Python cannot hand over: scale=ra.said("lambda t: 1 - t")."""
    return _Said(words)


# ---- a mesh
class Bones:
    """names; up: which bone each hangs on, -1 for none; at: where each stands, in the model; turn: how, as x y z w."""
    def __init__(self, names, up, at, turn=None):
        self.names, self.up, self.at = list(names), np.asarray(up, np.int32).reshape(-1), np.asarray(at, np.float32).reshape(-1, 3)
        self.turn = np.tile(np.float32([0, 0, 0, 1]), (len(self.names), 1)) if turn is None else np.asarray(turn, np.float32).reshape(-1, 4)
        if not len(self.names) == len(self.up) == len(self.at) == len(self.turn):
            raise Wrong(f"bones: {len(self.names)} names, {len(self.up)} in up, {len(self.at)} places, {len(self.turn)} turns")

    def __len__(self): return len(self.names)


def _first(bad):
    return tuple(int(i) for i in np.argwhere(bad)[0])


class _Edit:
    def __init__(self, *parts):
        self._p = parts

    def __getattr__(self, name):
        if name.startswith("_"):
            raise AttributeError(name)
        if name in ("list", "at"):
            raise Wrong(f"{name}() answers a recipe, not Python", "done(), and what you look for is in the arrays: v[f].mean(1) the middles of its triangles; near=(x, y, z) chooses a face there")
        if no := _missing("edit", name):
            raise no
        return lambda *a, **k: _Edit(*self._p, "." + name, *_args(a, k))

    def done(self, mat=None):
        o = _make(self._p, mat, True, False)
        m = next((p for p in self._p if isinstance(p, Mesh)), None)
        if m is not None and len(o.f) < .5 * len(m.f) and not {".delete", ".take", ".dissolve", ".weld", ".merge"} & {p for p in self._p if isinstance(p, str)}:
            # Points with nothing but flat round them carry no form: dense() makes them, and edit() takes what lies flat as one face.
            a = np.cross(m.v[m.f[:, 1]] - m.v[m.f[:, 0]], m.v[m.f[:, 2]] - m.v[m.f[:, 0]]).astype(np.float64)
            k, n = m.f.reshape(-1), np.zeros((len(m.v), 3))
            np.add.at(n, k, np.repeat(a, 3, 0))
            flat = np.linalg.norm(n, axis=1) > .99999 * np.bincount(k, np.repeat(np.linalg.norm(a, axis=1), 3), len(m.v))
            if flat.sum() > .5 * len(m.v):
                o.told = _shown({**getattr(o, "told", {}), "wrong": [*getattr(o, "told", {}).get("wrong", ()), f"edit: triangles that lie flat side by side are one face to it: {len(m.f)} came back as {len(o.f)}, and what dense() made is gone. Fix: dense() after .done()"]})
        return o


def _turn_words(x):
    return x.replace("turn one side's faces over (their corners the other way round)", "m = m.outward()")


def _uncut(m, n):
    """Corners of one point that lie at one place of the picture and are shaded unlike each other, by a number each group shares, -1 all others; None where there are none."""
    x = np.stack([m.f.reshape(-1).astype(np.int64), *np.float32(m.uv).reshape(-1, 2).view(np.int32).T.astype(np.int64)])
    i = np.lexsort(x)
    new = np.r_[True, (x[:, i[1:]] != x[:, i[:-1]]).any(0)]
    one = np.empty(len(i), np.int32)
    one[i] = np.cumsum(new) - 1
    n, first = n.reshape(-1, 3), i[new]
    odd = np.bincount(one, np.einsum("ij,ij->i", n, n[first][one]) < .999) > 0
    return np.where(odd[one], one, -1).reshape(-1, 3) if odd.any() else None


def _round(m, n):
    """n with those corners shaded as one, by how large their triangles are: over a hard edge in the middle of a piece of the picture runs a line, dark or bright."""
    one = m.__dict__.get("one")
    if one is None or one.shape != n.shape[:2] or m.uv is None:
        return n
    on = one.reshape(-1) >= 0
    g, f, uv = one.reshape(-1)[on], m.f.reshape(-1)[on], m.uv.reshape(-1, 2)[on]
    a = np.repeat(np.linalg.norm(np.cross(m.v[m.f[:, 1]] - m.v[m.f[:, 0]], m.v[m.f[:, 2]] - m.v[m.f[:, 0]]), axis=1), 3)[on] + 1e-30
    first = np.zeros(g.max() + 1, np.int64)
    first[g] = np.arange(len(g))
    # Whose triangles or places in the picture were changed by hand since then is as it is.
    good = np.bincount(g, (f != f[first[g]]) | (uv != uv[first[g]]).any(1)) == 0
    o = n.reshape(-1, 3).copy()
    s = np.stack([np.bincount(g, o[on, k] * a) for k in range(3)], 1)
    long = np.linalg.norm(s, axis=1)
    # Where they look against each other nothing lies between.
    good &= long > .2 * np.bincount(g, a)
    k = np.nonzero(on)[0][good[g]]
    o[k] = (s / np.maximum(long, 1e-30)[:, None])[g[good[g]]]
    return o.reshape(n.shape)


def _pieces(f, n):
    """Of each of n points the least point it hangs together with by the triangles f."""
    no = np.arange(n)
    while True:
        least, now = no[f].min(1), no.copy()
        for k in range(3):
            np.minimum.at(now, no[f[:, k]], least)
        now = now[now]
        if (now == no).all():
            return no
        no = now


_folds = []                      # where a sheet was told to come out through itself, and how thick it was
_plates = []                     # the sheets made thick in this run: middle, size, area, and the sum of their triangles' ways, to know a mirrored one by


def _plated(m, t):
    """What is wrong with a sheet made thick behind its front: where it lies over itself and its other layer is nearer than that; and where it is the mirror of one before with its front inward."""
    c, says = _f64(m.v)[m.f], []
    way = np.cross(c[:, 1] - c[:, 0], c[:, 2] - c[:, 0]) / 2
    area = np.linalg.norm(way, axis=1)
    if not area.sum() > 0:
        return says
    on, mid = np.flatnonzero(area > 1e-9 * area.sum()), c.mean(1)
    n = way[on] / area[on, None]
    a = ask("rays", path=npz(o=np.float32(mid[on] - n * 1e-3 * t), d=np.float32(-n)), on=[Mesh(m.v, m.f, _sure=True)], far=float(t))["arrays"]
    far, flat = a["t"].reshape(-1) + 1e-3 * t, np.einsum("ij,ij->i", a["n"], n) < -.5       # back to back: of layers that lie the same way up it comes out under both, where nobody looks
    bad = (a["body"].reshape(-1) >= 0) & flat & (far < .85 * t)
    if bad.sum() > 20 and area[on][bad].sum() > .005 * area.sum():
        i = on[bad][len(far[bad]) // 2]
        near = .05 * float(np.linalg.norm(np.ptp(m.v, axis=0)))
        if any(was == t and np.linalg.norm(at - mid[i]) < near for was, at in _folds):      # the light sheet of a heavy one that was told
            return says
        _folds.append((t, mid[i]))
        says.append(f"plate: it is made thick behind its front, and there this sheet lies over itself only {np.median(far[bad]) * 1e3:.2g} mm off: t={t * 1e3:.3g} mm comes out through the other layer on {100 * area[on][bad].sum() / area.sum():.2g} % of it, "
                    f"as at {mid[i].round(3).tolist()}. Fix: {f't={thin:.2g}, or ' if (thin := np.percentile(far[bad], 10) * .9) > .3 * t else ''}the turned part {max(1.1 * t - np.median(far[bad]), 0) * 1e3:.2g} mm farther off")
    lo, hi, sum_ = m.v.min(0).astype(np.float64), m.v.max(0).astype(np.float64), way.sum(0)
    size = float(np.linalg.norm(hi - lo))
    for l, h, big, was in _plates:
        for k in (0, 1):
            turn = np.ones(3)
            turn[k] = -1
            # The mirror of that one and not at the same place, as much of it, and nowhere near looking as a mirror has it.
            if abs(lo[k] + hi[k]) > .05 * size and np.abs(np.sort([l * turn, h * turn], 0) - [lo, hi]).max() < .01 * size and abs(big / area.sum() - 1) < .02 and np.linalg.norm(was) > .3 * big and np.linalg.norm(sum_ + was * turn) < .1 * np.linalg.norm(was):
                says.append(f"plate: this sheet at {((lo + hi) / 2).round(3).tolist()} is the mirror in {'xy'[k]} of the one at {((l + h) / 2).round(3).tolist()}, and its front looks the other way: outward there, inward here. Fix: m.f = m.f[:, ::-1] before plate(), and m.uv too if it has any")
                break
    _plates.append((lo, hi, float(area.sum()), sum_))
    del _plates[:-64]
    return says


def _open_to(m, p, off, least=.2):
    """Of places on m whether somebody outside sees them: of 24 ways away from it a part is free. An edge behind another thing, or in a wall, is nobody's to look at."""
    k = np.arange(24) + .5
    h, a = 1 - k / 12, k * 2.399963
    way = np.stack([np.sqrt(1 - h * h) * np.cos(a), np.sqrt(1 - h * h) * np.sin(a), h], 1)
    d = np.tile(way, (len(p), 1))
    t = ask("rays", path=npz(o=np.float32(np.repeat(p, 24, 0) + .2 * off * d), d=np.float32(d)), on=[m.copy(uv=None, n=None, c=None, bones=None, joints=None, weights=None)])["arrays"]
    return (t["body"].reshape(-1, 24) < 0).mean(1) >= least


_saws = {}                       # of each saw cut out of a grid and made fewer: where its teeth are, how deep, who made it: told when it is seen whether anything hides it


def _saws_seen(m=None):
    """Tells of those saws whose teeth one sees on m, and drops those that are on it and hidden; with no m, all that are left. Whether any was told."""
    told = False
    for x, (p, deep, by) in list(_saws.items()):
        if m is not None:
            size = float(np.linalg.norm(np.ptp(p, axis=0)))
            t = ask("rays", path=npz(o=np.float32(p)), on=[m.copy(uv=None, n=None, c=None, bones=None, joints=None, weights=None)])["arrays"]["t"].reshape(-1)
            if np.median(t) > .02 * size:       # it is not on this one, or lies elsewhere now
                continue
        del _saws[x]
        if (m is None or _open_to(m, p, deep).mean() > .5) and x not in _heard:
            _heard.add(x)
            print(f"relay_art{', ' if by else ''}{by}: {x}", file=sys.stderr, flush=True)
            told = True
    return told


def _sawn(who, m, later=None):
    """Of a sheet cut out of a grid by leaving triangles out: its edge goes along the grid's own lines and jumps from one to the next, teeth where an outline was meant. In words, or None."""
    if len(m.right().f) > 600000:
        return None
    x, to = np.unique(_f64(m.v) + 0., axis=0, return_inverse=True)
    f, n = to.reshape(-1)[m.f].astype(np.int64), len(x)
    a, b = f.T.reshape(-1), f[:, [1, 2, 0]].T.reshape(-1)
    _, e, many = np.unique(np.minimum(a, b) * n + np.maximum(a, b), return_inverse=True, return_counts=True)
    many = np.where(a == b, 0, many[e.reshape(-1)])
    rim, inner = many == 1, many == 2
    if rim.sum() < 60:
        return None
    to, back, once = np.full(n, -1), np.full(n, -1), (np.bincount(a[rim], minlength=n) == 1) & (np.bincount(b[rim], minlength=n) == 1)
    to[a[rim]], back[b[rim]] = b[rim], a[rim]
    i = np.nonzero(once)[0]
    way = np.cross(x[f[:, 1]] - x[f[:, 0]], x[f[:, 2]] - x[f[:, 0]])
    way = np.stack([np.bincount(f.reshape(-1), np.repeat(way[:, k], 3), n) for k in range(3)], 1)
    turn, p, q = np.zeros(n), x[i] - x[back[i]], x[to[i]] - x[i]
    turn[i] = np.degrees(np.arctan2(np.einsum("ij,ij->i", np.cross(p, q), way[i]) / np.maximum(np.linalg.norm(way[i], axis=1), 1e-30), np.einsum("ij,ij->i", p, q)))
    # A tooth: a turn, one edge, and as much of a turn back.
    i = i[once[to[i]]]
    j = to[i]
    on = (np.abs(turn[i]) > 25) & (np.abs(turn[i]) < 100) & (np.abs(turn[j]) > 25) & (np.abs(turn[i] + turn[j]) < 20)
    i, j = i[on], j[on]
    # From its inner corner the line it went along, or will, goes straight on into the sheet: that is the grid's, no edge somebody drew.
    at = np.where(turn[i] < 0, i, j)
    way = np.where((turn[i] < 0)[:, None], x[i] - x[back[i]], x[j] - x[to[j]])
    a, b = np.concatenate([a[inner], b[inner]]), np.concatenate([b[inner], a[inner]])
    s = np.argsort(a)
    a, b = a[s], b[s]
    from_, end, on = np.searchsorted(a, at), np.searchsorted(a, at, "right"), np.zeros(len(at), bool)
    for k in range(int((end - from_).max(initial=0))):
        g = np.nonzero(from_ + k < end)[0]
        d = x[b[from_[g] + k]] - x[at[g]]
        on[g] |= np.einsum("ij,ij->i", d, way[g]) > .94 * np.linalg.norm(d, axis=1) * np.linalg.norm(way[g], axis=1)
    i, j = i[on], j[on]
    if len(i) < 20:
        return None
    # By each edge that goes round.
    no, next_ = np.arange(n), np.where(once & (to >= 0), to, np.arange(n))
    for _ in range(int(np.ceil(np.log2(n))) + 1):
        no, next_ = np.minimum(no, no[next_]), next_[next_]
    whole, area = _pieces(f, n), np.linalg.norm(np.cross(x[f[:, 1]] - x[f[:, 0]], x[f[:, 2]] - x[f[:, 0]]), axis=1) / 2
    teeth, long = np.bincount(no[i], minlength=n), np.bincount(no[once], minlength=n)
    for k in np.argsort(-teeth)[:3]:
        if teeth[k] < 20 or teeth[k] < .1 * long[k]:
            continue
        mine = no[i] == k
        deep = np.median(np.linalg.norm(x[j[mine]] - x[i[mine]], axis=1) * np.sin(np.radians(np.abs(turn[i[mine]]))))
        size, p = np.linalg.norm(np.ptp(x[once & (no == k)], axis=0)), x[i[mine][mine.sum() // 2]].round(4).tolist()
        # The outline of something flat. A body's open end is within another thing, and how it is cut there nobody sees.
        mine = whole[f[:, 0]] == whole[k]
        if deep * 400 > size and np.linalg.norm(np.ptp(x[f[mine]].reshape(-1, 3), axis=0)) < size * 1.1 and area[mine].sum() < size ** 2 * .65 and _open_to(m, (x[i[no[i] == k]] + x[j[no[i] == k]]) / 2, deep).mean() > .5:
            name = m.mats[m.mat[mine.argmax()]]
            says = (f"{who}: {name}, {size * 1e3:.0f} mm across, is cut out along the lines of its grid: a saw of {teeth[k]} teeth, {deep * 1e3:.2g} mm deep, as round {p}. "
                    f"Fix: move the points of its edge onto your outline, or a grid {int(np.ceil(deep * 400 / size))} times as fine")
            if later is not None:
                later[says] = (x[i[no[i] == k]] + x[j[no[i] == k]]) / 2, deep
            return says
    return None


def _unlooked(m, used, mats):
    """Stuffs that nothing is said of, where looks are given under names that no triangle has, in words, or None."""
    bare, lost = [n for n in used if not mats[n]], [n for n in m.looks if n not in used]
    if not bare or not lost:
        return None
    one = len(bare) == 1
    return (f"material{'' if one else 's'} {', '.join(bare)} {'has' if one else 'have'} no look; the looks given are {', '.join(m.looks)}. Fix: " +
            (f"m.mats[{m.mats.index(bare[0])}] = {lost[0]!r}" if one and len(lost) == 1 else "the names of m.mats as keys of m.looks"))


def _sunk(m, used):
    """Hair that hangs under the ground all else stands on, in words, or None. What has roots in the ground, or no ground to stand on, is left alone."""
    hair = [m.mats.index(n) for n in used if "strips" in m.looks.get(n, {})]
    if not hair:
        return None
    is_ = np.isin(m.mat, hair)
    a, b = np.unique(m.f[is_]), np.unique(m.f[~is_])
    if not len(a) or not len(b):
        return None
    v, top = m.v, float(m.v[b, 2].max())
    least = max(.002, .004 * top)
    low = {n: float(v[np.unique(m.f[m.mat == m.mats.index(n)]), 2].min()) for n in used if m.mats.index(n) not in hair}
    on = min(low, key=lambda n: abs(low[n]))
    p = v[a[v[a, 2].argmin()]]
    for h in m.hairs:
        at, many = np.asarray(h["hair_at"]), np.asarray(h["hair_many"]).reshape(-1).astype(np.int64)
        root = np.cumsum(many) - many
        if len(at) and (at[root, 2] < -least).any():
            return None
        if len(at) and at[:, 2].min() < p[2]:
            p = at[at[:, 2].argmin()]
    deep = -float(p[2])
    if abs(low[on]) > least / 2 or deep < least or deep * 2 > top or deep < 2 * -min(low.values()):
        return None
    return (f"{', '.join(m.mats[i] for i in hair)} hangs {deep * 1e3:.3g} mm under z = 0, where {on} stands, lowest at {tuple(round(float(x), 3) for x in p)}. Fix: shorter or flatter hair there; "
            "of drawn lines lines[..., 2] = np.maximum(lines[..., 2], 0)")


class _Maps(dict):
    """The pictures of a bake by their names; one asked for as "edge=.004" has both, that and "edge", and is there once."""
    def __init__(self, x, asked):
        super().__init__(x)
        self.asked = asked

    def __missing__(self, k):
        if k in self.asked:
            return self[self.asked[k]]
        raise KeyError(k)

    def get(self, k, other=None): return self[k] if k in self else other
    def __contains__(self, k): return super().__contains__(k) or k in self.asked and super().__contains__(self.asked[k])


def _lit_through(m, used, mats):
    """Whiskers, lashes and threads thinner than the light goes in them: it comes out on every side, and they are paler than their colour. In words, or None."""
    for n in used:
        soft = mats[n].get("soft")
        if "soft_on" in mats[n] or not isinstance(soft, (int, float)) or soft <= 0:
            continue
        f = m.f[m.mat == m.mats.index(n)]
        at, f = np.unique(m.v[f.reshape(-1)].round(6), axis=0, return_inverse=True)
        f, at = f.reshape(-1, 3), _f64(at)
        _, of = np.unique(_pieces(f, len(at))[f[:, 0]], return_inverse=True)
        k = of.max() + 1
        a, b, c = at[f[:, 0]], at[f[:, 1]], at[f[:, 2]]
        mid = np.stack([np.bincount(of, a[:, i], k) for i in range(3)], 1) / np.bincount(of, minlength=k)[:, None]
        way = np.cross(b - a, c - a)
        area, room = np.bincount(of, np.linalg.norm(way, axis=1) / 2, k), np.bincount(of, np.einsum("ij,ij->i", a - mid[of], way) / 6, k)
        far = np.zeros(k)
        np.maximum.at(far, np.tile(of, 3), np.linalg.norm(np.concatenate([a, b, c]) - np.tile(mid[of], (3, 1)), axis=1))
        # Round and long: of a sheet, an ear or a leaf, the light is meant to come through.
        thick, long_ = 4 * np.abs(room) / np.maximum(area, 1e-30), 2 * far
        thin = (thick > 1e-5) & (thick < soft) & (long_ > 5 * thick) & (area < 2 * np.pi * thick * long_)
        if thin.sum() > 5 or area[thin].sum() > .5 * area.sum():
            d, rest = float(np.median(thick[thin])), not thin[area > .1 * area.max()].all()
            at = mid[thin][np.argmin(np.abs(thick[thin] - d))].round(3).tolist()
            return (f"{n}: soft={soft:g}, how far light goes in it, is more than {'parts of it are' if rest else 'it is'} thick: {thin.sum()} long thin pieces, some {d * 1e3:.2g} mm, as at {at}, shine paler than their colour. "
                    f"Fix: {'a material of their own, with ' if rest else ''}no soft{f', or soft={d / 8:.1g}' if d > 1e-3 else ''}")
    return None


def _nap(m, name, picture):
    """The nap of a cloth whose colour is a picture: its paint's own, paler (as stuff_nap in stuff/stuff.c). Left grey it lies on red cloth as a film of dust."""
    on = np.flatnonzero(m.mat == m.mats.index(name))
    t, x = _f64(m.v)[m.f[on]], _bytes(picture, f"{name}'s color")
    area = np.linalg.norm(np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]), axis=1) + 1e-20
    at = (np.nan_to_num(np.asarray(m.uv)[on].mean(1)) % 1 * (x.shape[1], x.shape[0])).astype(np.int64)
    c = x[x.shape[0] - 1 - at[:, 1] % x.shape[0], at[:, 0] % x.shape[1], :3] / 255.      # v goes up, its rows down
    c = np.average(np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4), axis=0, weights=area)
    c = .9 * c ** .65 + .02
    return tuple(round(float(y), 4) for y in np.where(c <= .0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - .055))


def _gleam(look, name):
    """The two lights of hair as strips, as material()'s words (stuff/dress.c): the white one off its face, `coat`, and the one that was inside it, `sheen_color`, as strong as it is light and never grey: its
    picture's own colour, the whole of it nearer to white. Both by the one number a maker has for how hair shines, rough: groomed hair, to .55, has both whole, and the smoother the narrower; dry or dusty hair throws
    them every way, and from .85 has no white one left. Real hairs, dark or light, are no less bright for being dark: what is said here is the same for both. What the maker says of coat, coat_rough, ior or specular rules."""
    x = _bytes(look["color"], f"{name}'s color")[::3, ::3] / 255.
    there = x[..., 3] > .36 if x.shape[2] == 4 else np.ones(x.shape[:2], bool)
    c = x[there][:, :3]
    c = np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4).mean(0) if len(c) else np.ones(3)
    rough = .6 if look.get("rough") is None else look["rough"]
    if np.ndim(rough) >= 2:
        rough = _bytes(rough, f"{name}'s rough")
        rough = (rough[..., 0] if rough.ndim == 3 else rough)[::3, ::3] / 255.
        rough = rough[there] if rough.shape == there.shape and there.any() else rough
    rough = float(np.percentile(rough, 25))            # its smoother quarter is what is seen to shine; roots, deep in the coat, are rougher
    sleek = min(max((.85 - rough) / .3, 0), 1)
    own = {"coat": .25 * sleek, "coat_rough": .28 * min(rough / .38, 1) + 1.2 * max(rough - .55, 0), "ior": 1.9, "specular": .38 * (.4 + .6 * sleek)}
    own = {k: round(float(own[k] if look.get(k) is None else look[k]), 4) for k in own}
    return own, _shade(own["specular"] * np.sqrt(c / max(c.max(), 1e-6)), 5)


class _Seen(dict):
    """What a look, a check or a bake said: of the mesh as it was then, not of what is made of it."""


class Mesh:
    """v (n, 3), f (m, 3); by corner uv (m, 3, 2), v up, and n (m, 3, 3), or one a point; c (n, 3) colours by point or one for all, 0..1 or uint8, as a screen has them;
    mat: a name, or a number a triangle into mats. joints, weights (n, 4) and bones: what holds each point. Change the arrays as you like."""
    def __init__(self, v, f, uv=None, n=None, c=None, mat="Body", mats=None, bones=None, joints=None, weights=None, _sure=False):
        _alive.add(self)
        self.v, self.f = np.asarray(v), np.asarray(f)
        self.uv, self.n = (None if x is None else np.asarray(x) for x in (uv, n))
        self.c = None if c is None else np.asarray(c) if _sure else _hue("c", c)
        if self.c is not None and self.c.shape in ((3,), (4,)):
            self.c = np.tile(self.c, (len(self.v), 1))
        if mat is None and len(mats or [0]) == 1:       # not said, as where it is not given
            mat = (mats or ["Body"])[0]
        self.mats = [mat] if isinstance(mat, str) else list(mats or [])
        self.mat = np.zeros(len(self.f), np.int64) if isinstance(mat, str) else np.asarray(mat)
        self.bones, self.joints, self.weights = bones, joints, weights
        self.clips = {}     # as clips= of write() takes them, which writes these where it is given none: those of a file that was read, or your own
        self.lent = {}      # those of them that are a body's this one was hung on: to move by, not to be written again
        self.shapes = {}    # what write() takes as shapes=: how far each point goes, (n, 3), or (2, n, 3), half way and all the way
        self.looks = {}     # what its materials are, as mats of write(): of what brings its own along, such as strands
        self.told = {}      # what was said of the last job that made this
        self.was = None     # of surface(again=): which point of the mesh before each is, -1 for a new one
        self.hairs = []     # real hairs, of strands(real=True): each {"hair_at": (points, 3) metres, "hair_many": points of each, "hair_wide", "hair_color" (linear), "said"}
        self.hulls, self.sockets = [], {}      # what it is collided with, meshes, and its named places, as sockets= of write() takes them: of a file that was read, or your own; write() takes them where it is given none
        self.sways, self.sway, self.loose = [], None, None      # of hung(loose=): the coarse cloths that lead it, by point which of them (0: none), and how freely each point swings
        if not _sure:
            self.right()

    def right(self):
        """Raises Wrong at the first array that cannot be: which, where, what number. Every job asks it."""
        # What was put there by hand may be lists, or one colour for all.
        for name in ("v", "f", "uv", "n", "c"):
            x = getattr(self, name)
            if x is not None and (name == "c" and getattr(x, "dtype", None) != np.uint8 or not isinstance(x, np.ndarray)):
                setattr(self, name, _hue("c", x) if name == "c" else np.asarray(x))
        if self.c is not None and self.c.shape in ((3,), (4,)):
            self.c = np.tile(self.c, (len(self.v), 1))
        v, f = self.v, self.f
        if v.ndim != 2 or v.shape[1:] != (3,) or not len(v):
            raise Wrong(f"v is {v.shape}, and points are (n, 3)")
        if f.ndim != 2 or f.shape[1:] != (3,) or not len(f):
            raise Wrong(f"f is {f.shape}, and triangles are (m, 3)", "a face of four corners a b c d is two: a b c, a c d" if f.ndim == 2 and f.shape[1:] == (4,) else None)
        if f.dtype.kind not in "iu":
            raise Wrong(f"f is of {f.dtype}, and corners are whole numbers")
        good = np.isfinite(v)
        if not good.all():
            i, k = _first(~good)
            raise Wrong(f"v[{i}, {k}] is {v[i, k]}")
        if f.min() < 0 or f.max() >= len(v):
            i, k = _first((f < 0) | (f >= len(v)))
            raise Wrong(f"f[{i}, {k}] is {f[i, k]}, and there are {len(v)} points")
        for name, wide in (("uv", 2), ("n", 3)):
            x = getattr(self, name)
            if x is None:
                continue
            if x.shape == (len(v), wide):
                x = x[f]
                setattr(self, name, x)
            if x.shape != (len(f), 3, wide):
                raise Wrong(f"{name} is {x.shape}, and it is ({len(f)}, 3, {wide}), one a corner, or ({len(v)}, {wide}), one a point")
            if not np.isfinite(x).all():
                at = _first(~np.isfinite(x))
                raise Wrong(f"{name}[{', '.join(map(str, at))}] is {x[at]}")
        if self.c is not None and (self.c.ndim != 2 or len(self.c) != len(v) or self.c.shape[1] not in (3, 4)):
            raise Wrong(f"c is {self.c.shape}, and colours are ({len(v)}, 3), one a point")
        # Set after it was made: a name for all, a name a triangle, or a number for all.
        if isinstance(self.mat, str):
            self.mats, self.mat = [self.mat], np.zeros(len(f), np.int64)
        self.mat = np.asarray(self.mat)
        if self.mat.dtype.kind in "UO" and self.mat.shape == (len(f),) and all(isinstance(x, str) for x in self.mat):
            names, self.mat = np.unique(self.mat.astype(str), return_inverse=True)
            self.mats = names.tolist()
        elif self.mat.shape == () and self.mat.dtype.kind in "iu":
            self.mat = np.full(len(f), self.mat)
        if self.mat.shape != (len(f),):
            raise Wrong(f"mat is {self.mat.shape}, and it is ({len(f)},), a number of mats for each triangle, or one name for all", "with fewer triangles all that is by triangle goes along: m.copy(f=m.f[on], mat=m.mat[on]), and uv, n where it has them")
        if self.mat.min() < 0 or self.mat.max() >= len(self.mats):
            i, = _first((self.mat < 0) | (self.mat >= len(self.mats)))
            raise Wrong(f"mat[{i}] is {self.mat[i]}, and there are {len(self.mats)} names in mats")
        if self.bones is not None:
            for name in ("joints", "weights"):
                x = getattr(self, name)
                if x is None or np.shape(x) != (len(v), 4):
                    raise Wrong(f"{name} is {None if x is None else np.shape(x)}, and with bones it is ({len(v)}, 4), four a point")
        return self

    def __repr__(self):
        lo, hi = self.v.min(0), self.v.max(0)
        return f"<Mesh {len(self.v)} points, {len(self.f)} triangles, {' x '.join(f'{x:.3g}' for x in hi - lo)} m, {', '.join(self.mats)}{', uv' if self.uv is not None else ''}{f', {len(self.bones)} bones' if self.bones is not None else ''}>"

    def _was(self, which):
        self.was = which
        return self

    def copy(self, **new):
        o = type(self).__new__(type(self))
        _alive.add(o)
        o.__dict__ = {k: x.copy() if isinstance(x, np.ndarray) else list(x) if isinstance(x, list) else dict(x) if k in ("shapes", "sockets") else x for k, x in self.__dict__.items()}
        # What was said when it was made is so of a copy too, unless its triangles or their places in the picture are others now.
        o.told = {} if isinstance(self.told, _Seen) or {"f", "uv"} & set(new) else dict(self.told)
        if {"f", "uv"} & set(new):
            o.__dict__.pop("one", None)
        o.__dict__.update(new)
        if new.get("c") is not None and not (isinstance(o.c, np.ndarray) and o.c.ndim == 2):       # one colour for all of it, as Mesh(c=) takes it
            o.c = _hue("c", o.c)
            o.c = np.tile(o.c, (len(o.v), 1)) if o.c.shape in ((3,), (4,)) else o.c
        return o

    def _tell(self, says):
        self.told = {**self.told, "wrong": [*self.told.get("wrong", ()), *_shown({"wrong": [says]})["wrong"]]}

    def _own_clips(self):
        return {n: c for n, c in self.clips.items() if self.lent.get(n) is not c} if self.bones is not None else {}

    def __add__(self, other):
        """Both in one mesh, as they lie: nothing is cut or welded, so open sheets go too. Where one has uv, n or c the other gets its own: 0, by its form, white. Of two with bones, such as a
        half and its mirror(), those that have one name and place are one."""
        if not isinstance(other, Mesh):
            return NotImplemented
        two = [self.right(), other.right()]
        boned = [m for m in two if m.bones is not None]
        if len(boned) == 1:
            raise Wrong("one of them has bones and the other has none", "body + other.hung(body): its loose pieces each go with the skin under them; whole=False for clothes")
        if boned and boned[0].bones.names != boned[1].bones.names:
            two = _one_skeleton(*two)
        names = list(dict.fromkeys(self.mats + other.mats))
        o = Mesh(np.concatenate([m.v for m in two]), np.concatenate([two[0].f.astype(np.int64), two[1].f.astype(np.int64) + len(self.v)]),
                 mat=np.concatenate([np.array([names.index(x) for x in m.mats])[m.mat] for m in two]), mats=names)
        if any(m.uv is not None for m in two):
            o.uv = np.concatenate([m.uv if m.uv is not None else np.zeros((len(m.f), 3, 2), np.float32) for m in two])
        if any(m.n is not None for m in two):
            o.n = np.concatenate([(m if m.n is not None else m.normals()).n for m in two])
        if any(m.c is not None for m in two):
            o.c = np.concatenate([m._shades() if m.c is not None else np.full((len(m.v), 3), 255, np.uint8) for m in two])
        if boned:
            wide = max(np.shape(m.weights)[1] for m in two)
            o.bones, o.clips = two[0].bones, {**two[1].clips, **two[0].clips}
            o.lent = {n: c for n, c in o.clips.items() if not any(n in m._own_clips() for m in two)}
            o.joints, o.weights = (np.concatenate([np.pad(np.asarray(x), ((0, 0), (0, wide - np.shape(x)[1]))) for x in y]) for y in ([m.joints for m in two], [m.weights for m in two]))
        for n in dict.fromkeys([*self.shapes, *other.shapes]):
            o.shapes[n] = np.concatenate([_two(m.shapes[n], n, len(m.v)) if n in m.shapes else np.zeros((2, len(m.v), 3), np.float32) for m in two], 1)
        worn = [{m.mats[i] for i in np.unique(m.mat)} for m in two]
        o.looks = {**other.looks, **{k: x for k, x in self.looks.items() if k in worn[0] or k not in worn[1]}}
        for k in [k for k in self.looks if k in other.looks and k in worn[0] & worn[1]]:
            a, b = self.looks[k], other.looks[k]
            if lost := [x for x in b if np.ndim(b[x]) >= 2 and b[x] is not a.get(x) and not np.array_equal(b[x], a.get(x))]:
                one = "one strands() on the two skins together, (a + b).strands(..), or, for a material more, " if "strips" in a and "strips" in b else ""
                _shown({"wrong": [f"+: both have a {k}, each with pictures of its own, and the second one wears those of the first now: {', '.join(lost)}. Fix: {one}another name for one of them, mat=\"{k}_2\""]})
        wrong = [x for m in two if not isinstance(m.told, _Seen) for x in m.told.get("wrong", ())]
        if wrong:
            o.told = {"wrong": wrong}
        o.hairs = self.hairs + other.hairs
        o.hulls, o.sockets = self.hulls + other.hulls, {**other.sockets, **self.sockets}
        if any("unhulled" in vars(m) for m in two):
            o.unhulled = True
        if self.sways or other.sways:
            o.sways = self.sways + other.sways
            o.sway = np.concatenate([np.where(m.sway > 0, m.sway + k, 0) if m.sway is not None else np.zeros(len(m.v), int) for m, k in zip(two, (0, len(self.sways)))])
            o.loose = np.concatenate([m.loose if m.loose is not None else np.zeros(len(m.v)) for m in two])
        return o

    def hung(self, on, whole=True, loose=None, stiff=1, _strips=False):
        """A copy with the bones of `on`, a body that has some: each loose piece goes as one with the skin nearest to it (eyes, buckles, hair); whole=False: each
        point with the skin nearest to it (clothes), and what hangs free of it, a skirt between two legs, with all that is near, the farther off the more evenly; whole="spine_05": all of it with that one bone, and nothing bends it (a plate, a helmet).
        loose=m.v[:, 2] < belt: what swings of it in Unreal, by point, True or 0 to 1 how freely; 0 where it is sewn or belted. A skirt, a cloak, a sash, a pouch on its strap.
        stiff: .1 silk, 1 wool, 10 leather. Of what is hung so each piece goes over those that lie nearer to the body, and none through body or plates."""
        if on.bones is None and not on.shapes:
            raise Wrong("hung(on=) is a mesh with bones, and this one has none", "body = body.rig() or .hold(bones) first")
        if loose is not None and on.bones is None:
            raise Wrong("hung(loose=) swings from a body with bones, and this one has none", "body = body.rig() or .hold(bones) first")
        if isinstance(whole, str):
            if on.bones is None or whole not in on.bones.names:
                near = difflib.get_close_matches(whole, on.bones.names if on.bones else (), 4, .3)
                raise Wrong(f"hung: there is no bone {whole}" + (f"; near it: {', '.join(near)}" if near else ""))
            o = self.copy(bones=on.bones, clips=on.clips, lent=dict(on.clips))
            o.joints, o.weights = np.full((len(self.v), 4), on.bones.names.index(whole)), np.tile(np.float32([1, 0, 0, 0]), (len(self.v), 1))
            return o if loose is None else _swings(o, on, loose, stiff)
        if len(self.v) and len(on.v):
            a, b = self.bounds(), on.bounds()
            big, apart = (float(np.linalg.norm(np.subtract(x[1], x[0]))) for x in (a, b)), float(np.linalg.norm(np.maximum(np.maximum(np.subtract(a[0], b[1]), np.subtract(b[0], a[1])), 0)))
            mine, its = big
            if apart > max(mine, its):
                _shown({"wrong": [f"hung: it lies {apart:.3g} m from the body it is hung on, which is {its:.3g} m from end to end, and it goes with bones that far off. Fix: lay it on the body first; both in metres, centimetres are m.move(scale=.01)"]})
            elif its > 30 * max(mine, 1e-9) and its > 20 and mine < 3:
                _shown({"wrong": [f"hung: the body is {its:.3g} m from end to end, and what hangs on it {mine:.3g} m. Fix: both in metres: a body in centimetres is body.move(scale=.01)"]})
        g = _job("hung", [on._arrays(), self._arrays()], whole=bool(whole), strips=_strips)["arrays"]
        c = np.asarray(on.f)[g["tri"].reshape(-1)]
        o = self.copy(bones=on.bones, clips=on.clips, lent=dict(on.clips))
        if on.bones is not None:
            o.joints, o.weights = _most(np.asarray(on.joints)[c].reshape(len(c), -1), (np.asarray(on.weights)[c] * g["share"][..., None]).reshape(len(c), -1))
        if not whole and on.bones is not None:
            _hangs_free(o, g["far"].reshape(-1))
        # Where that skin has shapes it goes with them, turned as the skin under it turns: fur on a lid, a scale on a jaw.
        new = [n for n in on.shapes if n not in self.shapes]
        if new:
            share = g["share"].reshape(len(c), 3).copy()
            one = self.f[(np.bincount(np.asarray(self.f).reshape(-1), minlength=len(self.v))[self.f] == 1).all(1)] if _strips else ()
            if len(one):        # a coat's ground lies on the skin in triangles each by itself: they bend with it, or stiff flakes stand out of a fold
                k = one.reshape(-1)
                h = _job("hung", [on._arrays(), {"v": self.v[k].astype(np.float32), "f": np.arange(len(k), dtype=np.uint32).reshape(-1, 3)}], whole=False, strips=False)["arrays"]
                c[k], share[k] = np.asarray(on.f)[h["tri"].reshape(-1)], h["share"].reshape(-1, 3)
        for n in new:
            o.shapes[n] = _along_with(_f64(on.v), _two(on.shapes[n], n, len(on.v)), c, share, _f64(self.v))
        return o if loose is None else _swings(o, on, loose, stiff)

    def _arrays(self, *also):
        self.right()
        a = {"v": self.v.astype(np.float32, copy=False), "f": self.f.astype(np.uint32, copy=False)}
        if self.uv is not None:
            a["uv"] = self.uv.astype(np.float32, copy=False)
        for k in also:
            if getattr(self, k) is not None:
                a[k] = getattr(self, k)
        if "n" in a:
            a["n"] = a["n"].astype(np.float32, copy=False)
        if "mat" in a:
            a["mat"] = a["mat"].astype(np.uint32, copy=False)
        if "c" in a:
            a["c"] = self._shades()
        return a

    def _soften(self):
        """Its n round at the hard edges that unwrap() could not cut at, for a normal picture that is baked for it so: over them a line would run, dark or bright. Without such a
        picture they stay hard: beside a small hole a large flat face would be shaded askew."""
        if self.__dict__.get("one") is None or self.__dict__.get("soft"):
            return
        n = self.n if self.n is not None else self.normals(50).n
        if n.shape != self.one.shape + (3,):
            return
        self.n, self.soft = _round(self, n), True
        if self.__dict__.get("t") is not None:
            t = self.t[..., :3] - self.n * (self.t[..., :3] * self.n).sum(-1, keepdims=True)
            self.t[..., :3] = t / np.maximum(np.linalg.norm(t, axis=-1, keepdims=True), 1e-20)

    def _shades(self):
        c = self.c[:, :3]
        return c if c.dtype == np.uint8 else np.clip(c * 255 + .5 if c.dtype.kind == "f" else c, 0, 255).astype(np.uint8)

    def _painted_on(self):
        """The colour at each point, 0 to 1, by point or out of its pictures; {} when it has none."""
        if self.c is not None:
            return {"hue": np.float32(self._shades() / 255)}
        o = np.full((len(self.v), 3), .5, np.float32)
        some = False
        for i, n in enumerate(self.mats):
            x, on = self.looks.get(n, {}).get("color"), np.asarray(self.mat) == i
            if self.uv is None or np.ndim(x) != 3 or not on.any():
                continue
            x, uv = np.asarray(x)[..., :3], self.uv[on].reshape(-1, 2) % 1
            x = x[((1 - uv[:, 1]) * x.shape[0]).astype(int).clip(0, x.shape[0] - 1), (uv[:, 0] * x.shape[1]).astype(int).clip(0, x.shape[1] - 1)]
            o[self.f[on].reshape(-1)] = x / 255 if x.dtype.kind in "ui" else x
            some = True
        return {"hue": o} if some else {}

    def _has(self, of, corners, share):
        """What `of` holds by point, at places on it: which corners, and how much of each. Bones, clips, shapes."""
        if of.bones is not None:
            self.bones, self.clips, self.lent = of.bones, dict(of.clips), dict(of.lent)
            self.joints, self.weights = _most(np.asarray(of.joints)[corners].reshape(len(corners), -1), (np.asarray(of.weights)[corners] * share[..., None]).reshape(len(corners), -1))
        self.hulls, self.sockets = list(of.hulls), dict(of.sockets)
        for n, x in of.shapes.items():
            self.shapes[n] = np.einsum("nk,snkj->snj", share, _two(x, n, len(of.v))[:, corners]).astype(np.float32)
        return self

    def _from(self, held, faces, points, share, mat, lies=None, call=""):
        """What the meshes this was made of had, by the triangle each of its own came of. lies: by point which copy it is of, and how each of those was moved, (k, 3, 4)."""
        at = np.cumsum([0] + [len(m.f) for m in held])
        names = list(dict.fromkeys(n for m in held for n in m.mats)) if mat is None else self.mats
        if mat is None:
            to = np.concatenate([np.array([names.index(n) for n in m.mats])[m.mat] for m in held])
            self.mat, self.mats = to[faces], names
        self.looks = {n: x for m in held for n, x in m.looks.items() if n in self.mats}
        base = np.cumsum([0] + [len(m.v) for m in held])
        corners = np.concatenate([m.f + b for m, b in zip(held, base)])[points]
        self.whence = (corners, share)
        if any(m.c is not None for m in held):
            bare = [", ".join(m.mats) for i, m in enumerate(held) if m.c is None and ((faces >= at[i]) & (faces < at[i + 1])).any()]
            if bare:
                _shown({"wrong": [f"c: {'; '.join(dict.fromkeys(bare))} came without colours to what has them, and is white. Fix: c= for each, as (n, 3) or one colour"]})
            c = np.concatenate([m._shades() if m.c is not None else np.full((len(m.v), 3), 255, np.uint8) for m in held])
            self.c = np.rint((c[corners] * share[..., None]).sum(1)).astype(np.uint8)
        one, own, tool = held[0], points < at[1], call in ("cut", "keep")
        if any(m.hulls or m.sockets for m in held[:1 if tool else None]):
            copies = np.unique(lies[0][own]) if lies else [0]
            put = lies[1][copies[0]] if lies and len(copies) else np.eye(4)[:3]
            for m in held[:1 if tool else None]:
                _put_along(self, m, put if m is one else np.eye(4)[:3])
            if self.hulls and (tool or len(copies) > 1):       # they were of the whole, or of one
                self.hulls, self.unhulled = [], True
        if not any(m.bones is not None or m.shapes or m.hairs or m.sways for m in held[:1 if tool else None]):
            return
        if not own.all() and tool:
            # What a saw laid bare goes with the skin beside it.
            new = self.v[~own].astype(np.float32)
            new = np.concatenate([new, new[:1].repeat(-len(new) % 3, 0)])
            g = _job("hung", [one._arrays(), {"v": new, "f": np.arange(len(new), dtype=np.uint32).reshape(-1, 3)}], whole=False, strips=False)["arrays"]
            corners, share, few = corners.copy(), share.copy(), (~own).sum()
            corners[~own], share[~own] = np.asarray(one.f)[g["tri"].reshape(-1)[:few]], g["share"].reshape(-1, 3)[:few]
        by, how = lies or (np.zeros(len(points), np.int64), np.eye(4)[None, :3])
        for n in dict.fromkeys(n for m in held[:1 if tool else None] for n in m.shapes):
            x = np.concatenate([_two(m.shapes[n], n, len(m.v)) if n in m.shapes else np.zeros((2, len(m.v), 3), np.float32) for m in held], 1)
            self.shapes[n] = np.einsum("nij,nk,snkj->sni", how[by][:, :, :3], share, x[:, corners], optimize=True).astype(np.float32)
        which = np.unique(by[own])
        if one.bones is not None:
            if not own.all() and not tool:
                raise Wrong(f"{call}: {', '.join(one.mats)} has bones, and what it is joined with has none", "body + horn.hung(body), each as it is; or join first, and rig() after it")
            self._has(one.copy(shapes={}, hulls=self.hulls, sockets=self.sockets), corners, share)
        elif lost := [", ".join(m.mats) for m in held if m.bones is not None] if not tool else ():
            self._tell(f"{call}: {'; '.join(lost)} has bones, and what comes has none. Fix: join first, and rig() after it; or body + horn.hung(body)")
        if held[0].sways:
            self._tell(f"{call}: what swings of it, by hung(loose=), does not come along. Fix: hung() after it")
        if len(which) > 1 or len(own) > 2 * len(one.v) and lies is None:
            if one.bones is not None or one.hairs:
                self._tell(f"{call}: its copies all hang on the one set of bones, which stands as it did" + (", and have no hairs of their own" if one.hairs else "") + ". Fix: bones, and hair, after it")
            return
        put = how[which[0]] if len(which) else np.eye(4)[:3]
        if (put != np.eye(4)[:3]).any():
            size = abs(np.linalg.det(put[:, :3])) ** (1 / 3)
            self.hairs = [{**h, "hair_at": (_f64(h["hair_at"]) @ put[:, :3].T + put[:, 3]).astype(np.float32), "hair_wide": np.asarray(h["hair_wide"]) * np.float32(size)} for h in one.hairs]
            if one.bones is not None or self.shapes:
                _put(self, put)
            return
        self.hairs = list(one.hairs)
        if call in ("", "fewer", "remesh", "retopo") and len(self.f) < len(one.f):
            self._thinned(one, call or "fewer")
        # Bent, or drawn out: nobody knows where its bones would be then. A little to and fro is the skin's own.
        way, most_ = self.v - np.einsum("nk,nkj->nj", share, _f64(one.v)[np.where(own[:, None], corners, 0)]), 0.
        lead = np.where(np.asarray(self.weights).max(1) > .5, np.take_along_axis(np.asarray(self.joints), np.asarray(self.weights).argmax(1)[:, None], 1)[:, 0], -1) if self.bones is not None else np.zeros(len(way), np.int64)
        for b in np.unique(lead[lead >= 0]):
            on = (lead == b) & own
            if on.sum() > .02 * len(on) and (far := float(np.linalg.norm(np.median(way[on], 0)))) > most_:
                most_, where = far, b
        if most_ > .03 * np.linalg.norm(np.ptp(_f64(one.v), axis=0)):
            self._tell(f"{call}: the skin {f'at {self.bones.names[where]} ' if self.bones is not None else ''}went {most_:.2g} m, and {'its bones stand where they stood' if self.bones is not None else 'its shapes go the ways they went'}. Fix: {call}() first, and {'rig()' if self.bones is not None else 'm.shapes'} after it")

    def carried(self, x):
        """Numbers at the points of the mesh this was made of (of several: one after another), at the points of this one."""
        if "whence" not in self.__dict__:
            raise Wrong("carried: this mesh was not made of another", "it is for what plate(), tailored(), settled(finer=, thick=), fewer() and the like give back")
        corners, share = self.whence
        x = np.asarray(x)
        return np.einsum("nk,nk...->n...", share, x[corners])

    def __dir__(self):
        return sorted({*super().__dir__(), *_CALLS.get("m", "").split()})

    def bounds(self):
        """((x, y, z), (x, y, z)), to place others by."""
        v = _f64(self.v)[np.unique(self.f)]
        return tuple(v.min(0).tolist()), tuple(v.max(0).tolist())

    def on(self, at, way=(0, 0, -1)):
        """Where a ray from `at` along `way` meets it first: p.at, p.n square to it, and p.point((0, 0, .01)) 1 cm off it, z out and y up; refused where it meets nothing."""
        at, way = _f64(at).reshape(-1), _f64(way).reshape(-1)
        if at.shape != (3,) or way.shape != (3,) or not np.isfinite([at, way]).all() or not np.linalg.norm(way) > 0:
            raise Wrong("on: at is a place, (x, y, z), and way where the ray goes from there", "m.on((0, 0, 9))")
        way = way / np.linalg.norm(way)
        a, b, c = (_f64(self.v)[self.f[:, k]] - at for k in range(3))
        u, v, w = ((np.cross(x, y) @ way) for x, y in ((b, c), (c, a), (a, b)))
        all_ = u + v + w
        hit = np.flatnonzero((np.minimum(np.minimum(u, v), w) >= 0) != (np.maximum(np.maximum(u, v), w) <= 0))
        t = np.einsum("ij,ij->i", (a[hit] * u[hit, None] + b[hit] * v[hit, None] + c[hit] * w[hit, None]) / all_[hit, None], np.broadcast_to(way, (len(hit), 3)))
        if not (t >= 0).any():
            raise Wrong(f"on: from {at.round(3).tolist()} along {way.round(2).tolist()} nothing of it is met", f"it lies from {np.round(self.bounds()[0], 3).tolist()} to {np.round(self.bounds()[1], 3).tolist()}")
        k = np.where(t >= 0, t, np.inf).argmin()
        i, p = hit[k], at + t[k] * way
        z = np.cross(b[i] - a[i], c[i] - a[i])
        z /= np.linalg.norm(z)
        y = np.eye(3)[2 if abs(z[2]) < .99 else 1]
        y = y - y @ z * z
        y /= np.linalg.norm(y)
        turn = np.stack([np.cross(y, z), y, z])
        return types.SimpleNamespace(at=p, n=z, point=lambda q: p + _f64(q) @ turn)

    def edit(self):
        """Its faces and edges, chosen and changed one call after another, as spec("edit") has them; .done() makes the mesh: m.edit().extrude("top", by=.1, name="neck").bevel("neck.rim", .004).done()"""
        return _Edit(self, ".edit()")

    def __getattr__(self, name):
        # Every call a solid has in a recipe is one of a mesh, with mat= for the name of what comes of it: spec("solids"), spec("modelling"), spec("sculpt").
        if name.startswith("_") or name in ("whence", "one", "soft", "t"):
            raise AttributeError(name)
        if no := _missing("m", name, [x for x in dir(type(self)) if x[0] != "_"]):
            raise no

        def run(*a, **k):
            mat = k.pop("mat", None)
            one = a[0] if a else next(iter(k.values()), None)
            one = float(one) if name in ("thicken", "bevel", "bend", "rough") and np.ndim(one) == 0 and isinstance(one, (int, float, np.number)) and len(self.v) else None
            if one is not None and name == "thicken" and self._shut():        # a sheet may well be drawn out longer than it is wide
                _fits("thicken: t", one, self.v)
            o = _make([self, "." + name, *_args(a, k)], mat, True, False)
            if one is not None and (says := self._overdone(name, one, a, k, o)):
                o._tell(says)
            return o
        run.__name__ = name
        return run

    def _shut(self):
        try:
            return not len(self._rims())
        except Wrong:
            return True

    def _overdone(self, name, one, a, k, o):
        """What a number given to a solid's call cannot do on this mesh, in words, or None."""
        size = np.ptp(_f64(self.v), axis=0)
        if name == "thicken" and one > size.min() / 2 > 0 and self._shut():
            return f"thicken: walls of {one:.3g} m inward in a closed body that is {size.min():.3g} m through: they pass each other, and no hollow is left. Fix: under {size.min() / 2:.2g}, or {-one:.3g} for walls outward"
        if name == "bevel" and one > size.min() / 2 > 0 and len(o.v) and not {"within", "sharp"} & {*k} and len(a) < 3:
            vol = lambda m: abs(np.einsum("ij,ij->i", _f64(m.v)[m.f[:, 0]], np.cross(_f64(m.v)[m.f[:, 1]], _f64(m.v)[m.f[:, 2]])).sum())      # noqa: E731
            if (lost := 1 - vol(o) / max(vol(self), 1e-30)) > .4 and self._shut():
                return f"bevel: {one:.3g} m on what is {size.min():.3g} m through: the faces themselves are cut away, {100 * lost:.0f} % of the body is gone. Fix: under {size.min() / 2:.2g}"
        if name == "bend" and abs(one) >= 10 and not {"start", "end"} & {*k} and len(a) < 3:
            way = k.get("axis", a[1] if len(a) > 1 else "x")
            if way in ("x", "y", "z") and size["xyz".index(way)] > 0:
                x = self.v[:, "xyz".index(way)]
                x = (x - x.min()) / np.ptp(x)
                if not ((x > .02) & (x < .98)).any():
                    return f"bend: nothing but its two ends has points along {way}, so it leans over and is not bent. Fix: m.dense({size['xyz'.index(way)] / 24:.2g}).bend({one:g}{f', axis={way!r}' if way != 'x' else ''})"
        if name == "rough" and isinstance(lump := k.get("size", a[1] if len(a) > 1 else None), (int, float, np.number)) and lump > 0:
            e = _f64(self.v)[self.f]
            least = np.linalg.norm(e - np.roll(e, 1, 1), axis=2).min(1)
            if (wide := np.sqrt(np.linalg.norm(np.cross(e[:, 1] - e[:, 0], e[:, 2] - e[:, 0]), axis=1)))[least > lump].__pow__(2).sum() > .9 * (wide ** 2).sum():
                return f"rough: lumps of {lump * 1e3:.3g} mm on triangles {np.median(least) * 1e3:.3g} mm wide: its corners move a little, and its faces stay flat. Fix: m.dense({lump / 4:.2g}).rough({one:g}, size={lump:g})"
        return None

    def snap(self, at, way, of=None, old=0., seed=1, rough=1., grain=None, fine=None, mat=None):
        """Broken off at `at`, all past it towards `way` gone, before fewer() and unwrap(). of= "horn" "claw" "tooth" "bone", left out by the name of its stuff there: horn breaks blunt, a shell in
        low steps with torn flakes round a rough core of bone, a claw with less bone in it; a tooth in a smooth slanting hollow with a sharp edge, dentine inside a rim of enamel; bone in points, honeycomb within; cracks run down from the rim.
        old: 0 broken today .. 1 long ago, worn round. rough: 1 as it mostly is, 0.3 nearly even, 2 wild; seed: another break; fine: metres between its points.
        o.broken: 1 by point where the break is, o.core: 1 where that is bone or dentine, for your paint; colours it has go on over the break so: paler within, old ones dark. An open root stays open.
        of="stone", or grain="x": as a solid's snap, of stone and of wood."""
        self.right()
        known = {"claw": ("claw", "talon", "hoof", "beak", "nail"), "horn": ("horn", "antler"), "tooth": ("tooth", "teeth", "fang", "tusk", "ivory"), "bone": ("bone", "skull", "rib")}
        at, way = _f64(at).reshape(-1), _f64(way).reshape(-1)
        if at.shape != (3,) or way.shape != (3,) or not np.isfinite([at, way]).all() or not np.linalg.norm(way) > 0:
            raise Wrong("snap: at is a place on the axis of the thing, (x, y, z), and way where what goes lies from there", "m.snap(line[60], line[62] - line[58])")
        if of is not None and of not in (*known, "stone"):
            raise Wrong(f"snap: of is {of!r}", 'of= "horn" "claw" "tooth" "bone" "stone"; grain="x" for wood')
        if not 0 <= old <= 1:
            raise Wrong(f"snap: old is {old!r}", "0 broken today .. 1 worn round since long ago")
        if self.bones is not None:
            raise Wrong("snap: it has bones, and the break has none", "snap() first, then the bones")
        way = way / np.linalg.norm(way)
        v, f = _f64(self.v), self.f

        def solid_s():
            k = {n: x for n, x in (("rough", rough if rough != 1 else None), ("grain", grain), ("fine", fine), ("seed", seed if seed != 1 else None)) if x is not None}
            return _make([self, ".snap", *_args((at.tolist(), way.tolist()), k)], mat, True, False)
        if grain is not None or of == "stone":
            return solid_s()
        # Where the plane goes through it: the ring round `at`, and what hangs together with that.
        _, one = np.unique(self.v, axis=0, return_inverse=True)
        w = one.reshape(-1)[f]
        z = ((v - at) @ way)[f]
        on = np.flatnonzero((z.min(1) < 0) & (z.max(1) >= 0))
        if not len(on):
            raise Wrong(f"snap: the plane at {at.round(4).tolist()} goes through nothing of it", "at= on its axis, way= along it")
        rings = _pieces(w[on], w.max() + 1)[w[on][:, 0]]
        c = v[f[on]].mean(1)
        far = np.linalg.norm(c - at, axis=1)
        side = np.cross(way, np.eye(3)[np.abs(way).argmin()])
        side /= np.linalg.norm(side)
        up = np.cross(way, side)
        # The one that goes round `at`, not a rib of the horn that the plane touches too.
        _, which = np.unique(rings, return_inverse=True)
        which = which.reshape(-1)
        sector = ((np.arctan2((c - at) @ up, (c - at) @ side) / (2 * np.pi) + 1) * 12).astype(int) % 12
        seen = np.zeros((which.max() + 1, 12), bool)
        seen[which, sector] = True
        round_it = seen.sum(1)[which] >= 9
        ring = on[which == which[np.where(round_it | ~round_it.any(), far, np.inf).argmin()]]
        whole = _pieces(w, w.max() + 1)[w[:, 0]]
        own = whole == whole[ring[0]]
        name = self.mats[int(np.asarray(self.mat)[ring[0]])] if len(self.mats) else ""
        of = of or next((k for k, x in known.items() if any(y in name.lower() for y in x)), None)
        if of is None:
            return solid_s()
        # Its outline there, as far as it goes each way from its middle.
        a, b = v[f[ring]], z[ring]
        cut = []
        for i, j in ((0, 1), (1, 2), (2, 0)):
            k = (b[:, i] < 0) != (b[:, j] < 0)
            cut.append(a[k, i] + (a[k, j] - a[k, i]) * (b[k, i] / (b[k, i] - b[k, j]))[:, None])
        cut = np.concatenate(cut)
        mid = (cut.min(0) + cut.max(0)) / 2
        x, y = (cut - mid) @ side, (cut - mid) @ up
        turn, far = np.arctan2(y, x), np.hypot(x, y)
        bins = 72
        at_ = ((turn / (2 * np.pi) + 1) * bins).astype(int) % bins
        rim = np.zeros(bins)
        np.maximum.at(rim, at_, far)
        has = np.flatnonzero(rim > 0)
        rim = np.interp(np.arange(bins), has, rim[has], period=bins)
        r, most = float(np.sqrt((rim ** 2).mean())), float(rim.max())
        cell = fine or r / 80
        if not (cell > 0 and most / cell < 700):
            raise Wrong(f"snap: fine is {fine!r}, and it is metres between the points of the break", f"some {r / 80:.2g}")
        n = int(np.ceil(1.3 * most / cell))
        g = np.arange(-n, n + 1) * cell
        x, y = (q.reshape(-1) for q in np.meshgrid(g, g, indexing="ij"))
        h, core = _break(x / r, y / r, np.interp(np.arctan2(y, x) / (2 * np.pi) * bins - .5, np.arange(bins), rim, period=bins) / r, of, int(seed), float(rough), float(old), len(g))
        h = h * r
        # No needle of a single point: a mesh has none to spare for it.
        h = np.pad(h.reshape(len(g), -1), 2, "edge")
        for _ in range(2):
            h = (h[:-2] + 2 * h[1:-1] + h[2:]) / 4
            h = (h[:, :-2] + 2 * h[:, 1:-1] + h[:, 2:]) / 4
        h = h.reshape(-1)
        # What goes is cut out with a block whose underside is the break; its tip comes loose above that and is left away.
        high, many = float(h.max() + 1.2 * r), 2 * n + 1
        low = mid + x[:, None] * side + y[:, None] * up
        p = np.concatenate([low + h[:, None] * way, low + high * way])
        i = (np.arange(many - 1)[:, None] * many + np.arange(many - 1)).reshape(-1)
        under = np.concatenate([np.stack([i, i + 1, i + many], 1), np.stack([i + 1, i + many + 1, i + many], 1)])
        e = np.arange(many - 1)
        last = many * (many - 1)
        edge = np.concatenate([np.stack([e, e + 1], 1)[:, ::-1], np.stack([last + e, last + e + 1], 1), np.stack([e * many, (e + 1) * many], 1), np.stack([e * many + many - 1, (e + 1) * many + many - 1], 1)[:, ::-1]])
        q = edge + many * many
        block = Mesh(np.float32(p), np.concatenate([under, under[:, ::-1] + many * many, np.stack([edge[:, 0], edge[:, 1], q[:, 1]], 1), np.stack([edge[:, 0], q[:, 1], q[:, 0]], 1)]), mat="Broken_")
        if self.c is not None:
            block.c = np.tile(self._shades()[f[ring]].reshape(-1, 3).mean(0).astype(np.uint8), (len(p), 1))
        one_ = self if own.all() else self._only(own)
        # An open root, as of a horn set into the skin, is shut for the saw and open again after it.
        g = w if own.all() else w[own]
        e = np.concatenate([g[:, [0, 1]], g[:, [1, 2]], g[:, [2, 0]]])
        way_, back = e @ np.int64([w.max() + 1, 1]), e[:, ::-1] @ np.int64([w.max() + 1, 1])
        open_ = np.flatnonzero(~np.isin(way_, back))
        if len(open_):
            e = np.concatenate([one_.f[:, [0, 1]], one_.f[:, [1, 2]], one_.f[:, [2, 0]]])[open_]
            hole = np.unique(_pieces(np.c_[w_ := np.concatenate([g[:, [0, 1]], g[:, [1, 2]], g[:, [2, 0]]])[open_], w_[:, 0]], w.max() + 1)[w_[:, 0]], return_inverse=True)[1].reshape(-1)
            # Only what the saw does not reach: a hole there is a fault to be told of.
            q = v[e[:, 0]] - mid
            z_, x_ = q @ way, np.maximum(np.abs(q @ side), np.abs(q @ up))
            if ((z_ < h.min()) | (z_ > high) | (x_ > 1.3 * most)).all():
                k = np.bincount(hole)
                c_ = np.stack([np.bincount(hole, v[e[:, 0], i]) for i in range(3)], 1) / k[:, None]
                lid = np.stack([e[:, 1], e[:, 0], len(self.v) + hole], 1)
                one_ = one_.copy(v=np.concatenate([self.v, np.asarray(c_, self.v.dtype)]), f=np.concatenate([one_.f, lid]), mat=np.concatenate([np.asarray(one_.mat), np.full(len(lid), len(one_.mats))]), n=None, shapes={m_: np.concatenate([_two(x, m_, len(self.v)), np.zeros((2, len(k), 3), np.float32)], 1) for m_, x in self.shapes.items()}, **{"c": None if self.c is None else np.concatenate([self.c, self.c[:1].repeat(len(k), 0)]), "uv": None if one_.uv is None else np.concatenate([one_.uv, np.zeros((len(lid), 3, 2), one_.uv.dtype)])})
                one_.mats = [*one_.mats, "Lid_"]
        o = _make([one_, ".cut(", block, ")"], mat, True, False)
        if "Lid_" in o.mats:
            o = o._only(np.asarray(o.mat) != o.mats.index("Lid_"))
        # By the block's own stuff it is known what the break made.
        new = np.asarray([k.startswith("Broken_") for k in o.mats])[np.asarray(o.mat)]
        _, one = np.unique(o.v, axis=0, return_inverse=True)
        piece = np.unique(_pieces(one.reshape(-1)[o.f], one.max() + 1)[one.reshape(-1)[o.f[:, 0]]], return_inverse=True)[1].reshape(-1)
        top = new & ((_f64(o.v)[o.f].mean(1) - mid) @ way > high - 1e-3 * r)
        gone = np.isin(piece, np.unique(piece[top]))
        # A crumb that the cracks left loose goes too.
        size = np.bincount(piece)
        gone |= (size < .02 * size.max())[piece] & np.isin(piece, np.unique(piece[new]))
        if gone.all() or not (new & ~gone).any():
            raise Wrong(f"snap: nothing of it is left behind the break at {at.round(4).tolist()}", "way= from there to the end that goes")
        if name in o.mats:
            o.mat = np.where(new, o.mats.index(name), o.mat)
        ours = ("Broken_", "Lid_")
        o.mats, o.mat = [k for k in o.mats if not k.startswith(ours)], np.asarray([sum(not k.startswith(ours) for k in o.mats[:i]) for i in range(len(o.mats))])[o.mat]
        o, new = o._only(~gone), new[~gone]
        used, to = np.unique(o.f, return_inverse=True)
        mark = np.zeros(len(o.v), np.float32)
        mark[o.f[new]] = 1
        mark = mark[used]
        q = (_f64(o.v)[used] - mid) @ np.stack([side, up], 1)
        q = np.clip(np.round(q / cell).astype(int) + n, 0, 2 * n)
        q = q[:, 0] * (2 * n + 1) + q[:, 1]
        core = np.where(mark > 0, core[q], 0).astype(np.float32)
        if o.c is not None:
            # What lies deep in it is darker: pores, cracks, and in an old one the dirt that stays there.
            on = mark > 0
            flat = h.reshape(2 * n + 1, -1)
            k = max(int(round(.12 * r / cell)), 1)
            flat = np.pad(flat, k, "edge").cumsum(0).cumsum(1)
            flat = np.pad(flat, ((1, 0), (1, 0)))
            e = 2 * k + 1
            deep = (flat[e:, e:] - flat[:-e, e:] - flat[e:, :-e] + flat[:-e, :-e]) / e ** 2 - h.reshape(2 * n + 1, -1)
            deep = np.clip(deep.reshape(-1)[q[on]] / (.06 * r), -1, 1.5)[:, None]
            c = _f64(o.c).copy()
            was = c[used[on], :3]
            inner = np.array({"horn": (196, 180, 150), "claw": (176, 156, 124), "tooth": (200, 168, 112), "bone": (188, 160, 124)}[of], float)
            outer = {"horn": .72 * was + .28 * np.array((214, 192, 152)), "claw": .78 * was + .22 * np.array((214, 192, 152)), "tooth": .5 * was + .5 * np.array((236, 228, 208)), "bone": .6 * was + .4 * np.array((226, 214, 190))}[of]
            outer = outer + .7 * old * (was - outer)
            p = core[on][:, None]
            now = outer * (1 - p) + (.25 * was + .75 * inner) * p
            now = now * (1 - .12 * old) * (1 - p * .38 * old) + (.25 * old) * (np.array((70, 55, 38)) - now) * np.clip(deep + .5, 0, 1)
            c[used[on], :3] = np.clip(now * (1 - (.16 + .2 * old) * deep), 0, 255)
            o.c = c.astype(np.asarray(o.c).dtype)
        o = o.copy(v=o.v[used], f=to.reshape(-1, 3), c=None if o.c is None else np.asarray(o.c)[used], shapes={k: np.asarray(x)[..., used, :] for k, x in o.shapes.items()}, whence=tuple(x[used] for x in o.whence))
        if not own.all():
            k = len(o.v)
            o = o + self._only(~own)
            mark, core = (np.concatenate([x[:k], np.zeros(len(o.v) - k, np.float32)]) for x in (mark, core))
        o.broken, o.core = mark, core
        return o

    def drawn_to(self, *photos, far=None, fine=None):
        """A copy bent until its outline is the one these photographs have, by the names match keeps their cameras under: m.drawn_to("1", "side"). What is finer than the
        bend stays. far: metres that an outline may be off to be taken, a 16th of its size as a rule; fine: the smallest bend, a 10th (finer takes in the outline's own noise, as lumps). .told says how far off it was and is."""
        r = _job("drawn", [self._arrays("mat")], photos=[str(p) for p in photos], far=far, fine=fine)
        o = self.copy(v=r["arrays"]["v"], n=None)
        # A right model that stands beside where the photos have it is bent all the same, and no more right.
        d = _f64(o.v) - _f64(self.v)
        way, all_ = np.median(d, 0), float(np.sqrt((d ** 2).sum(1).mean()))
        if np.linalg.norm(way) > .6 * all_ and all_ > .01 * np.linalg.norm(np.ptp(_f64(self.v), axis=0)):
            r["wrong"] = [*r.get("wrong", ()), f"drawn_to: most of this was one way, {np.round(way * 1e3, 1).tolist()} mm: the model stands beside where the photos have it, and was bent to reach there. "
                                               "Fix: m.move() it to where match has its points, and then drawn_to(); y = 0 is their middle unless one of them was given its y"]
        o.told = _shown({k: r[k] for k in ("off", "wrong") if k in r})
        return o

    def on_photo(self, photo, p):
        """Where places p (.., 3) of this mesh, such as maps["p"] of a bake, are on a photograph whose camera match keeps: (.., 3), its pixels across and down, and how squarely
        it sees them there, 1 straight on, 0 hidden. What you draw on the photo goes onto the texture by it: o = low.on_photo("1", maps["p"]); see = o[..., 2] > .3;
        mask[see] = drawn[o[see][:, 1].astype(int), o[see][:, 0].astype(int)]."""
        p = np.asarray(p, np.float32)
        return _job("onto", [{**self._arrays("mat"), "p": p.reshape(-1, 3)}], photos=[str(photo)])["arrays"]["xy"].reshape(p.shape)

    def smooth(self, size, on=(), gap=.001):
        """A copy whose form is rounded off where it is finer than so many metres, and as large as it was; the rest of it stays. size: one, or by point, 0 where nothing is to go.
        on=[meshes]: it stays gap clear of what it lies on, as cloth that is ironed: o.smooth(.008, on=[body])."""
        by = np.asarray(size, np.float64)
        if by.shape not in ((), (len(self.v),)) or not np.isfinite(by).all() or by.min() < 0 or not by.max() > 0:
            raise Wrong(f"smooth({size!r}): how fine a form goes is in metres, over 0" if by.ndim == 0 else f"smooth: size is {by.shape}, and it is metres, one or for each of its {len(self.v)} points, over 0 somewhere", "smooth(.01) takes off what is finer than a centimetre")
        if by.max() > (wide := float(np.ptp(_f64(self.v), axis=0).max())):
            raise Wrong(f"smooth({by.max():g}): on a mesh that is {by.max():g} m, and it is {wide:.3g} m itself: nothing of it would be left", f"smooth({wide / 50:.1g}): what is finer than that goes; a solid's steps are m.edit().smooth(1).done()")
        by, size = by if by.ndim else None, by.max()
        v, f = self.v.astype(np.float64), self.f
        _, one, to = np.unique(v, axis=0, return_index=True, return_inverse=True)      # one point where corners meet
        to = to.reshape(-1)
        e = to[np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]])]
        e, times = np.unique(np.sort(e[e[:, 0] != e[:, 1]], 1) @ np.int64([len(one), 1]), return_counts=True)
        a, b = e // len(one), e % len(one)
        x, many = v[one], len(one)
        long = np.median(np.linalg.norm(x[a] - x[b], axis=1))
        # An open edge is evened along itself alone: what lies inward of it, here one point and there two, would make it wavy.
        edge = np.zeros(many, bool)
        edge[np.r_[a[times == 1], b[times == 1]]] = True
        to_a, to_b = (_f64(~edge[k] | (times == 1)) for k in (a, b))
        near = np.maximum(np.bincount(a, to_a, many) + np.bincount(b, to_b, many), 1)[:, None]
        turns = int(np.clip(np.ceil(7 * (size / (2 * np.pi * long)) ** 2), 1, 600))
        rate = .7 if by is None else .7 * ((by[one] / size) ** 2)[:, None]

        def calm(x):
            for _ in range(turns):
                x = x + rate * (np.stack([np.bincount(a, x[b, k] * to_a, many) + np.bincount(b, x[a, k] * to_b, many) for k in range(3)], 1) / near - x)
            return x
        # What the large form lost is given back.
        soft = calm(x)
        x = soft + calm(x - soft)
        on = [on] if isinstance(on, Mesh) else list(on)
        for _ in range(3 if on else 0):
            a = ask("rays", path=npz(o=np.float32(x)), on=on, far=float(max(4 * gap, size)))["arrays"]
            hit = np.flatnonzero(a["body"] >= 0)
            deep = np.einsum("ij,ij->i", x[hit] - a["p"][hit], a["n"][hit])
            low = deep < gap
            x[hit[low]] += a["n"][hit[low]] * (gap - deep[low])[:, None]
        return self.copy(v=x[to].astype(np.float32), n=None)

    def _named(self, along):
        """Edges along lines as a job takes them, (k, 3), the third which line, and the lines' names."""
        many = len(self.v)
        if not isinstance(along, dict):
            along = {str(i): x for i, x in enumerate(along if isinstance(along, (list, tuple)) and len(along) and np.ndim(along[0]) else [along])}
        o = []
        for i, (name, x) in enumerate(along.items()):
            x = np.asarray(x)
            if x.ndim == 1 and (x.dtype == bool and len(x) == many or x.dtype.kind in "iu"):        # points: every edge between two of them
                on = np.zeros(many, bool)
                on[x] = True
                e = np.concatenate([self.f[:, [0, 1]], self.f[:, [1, 2]], self.f[:, [2, 0]]])
                x = np.unique(np.sort(e[on[e].all(1)], 1), axis=0)
            if x.ndim != 2 or x.shape[1] != 2 or x.dtype.kind not in "iu" or len(x) and not (0 <= x.min() and x.max() < many):
                raise Wrong(f"fewer: along {name} is {x.shape} of {x.dtype}, and it is edges (k, 2), or points: numbers of its {many} points, or as many bools")
            o.append(np.c_[x, np.full(len(x), i)])
        return np.concatenate(o).astype(np.uint32), list(along)

    def fewer(self, tris=None, error=None, keep=None, along=None, **k):
        """With no more than so many triangles, or no farther off than error= metres. keep=: more of them left in some places, a number a point or a triangle, 1 as usual and
        8 for eight times as many: low = m.fewer(tris=6000, keep=1 + 7 * np.exp(-(np.linalg.norm(m.v - eye, axis=1) / .03) ** 2)).
        along=: lines of the mesh that stay lines, however few are left: edges (k, 2), points by number or a bool each (all edges between two of them), or a dict of such; along=m.lines for
        those of ra.sheet(). They stand in .lines of what comes. They cost triangles: with very few it is truer all over without. Of a mesh without uv or n."""
        said_ = {n: x for n, x in (("tris", tris), ("error", error)) if x is not None}
        along, names = self._named(along) if along is not None and len(along) else (np.zeros((0, 3), np.uint32), [])
        if len(along) and (self.uv is not None or self.n is not None or error is not None or tris is None):
            raise Wrong(f"fewer: along= is for a mesh without uv and n, and this has {'uv' if self.uv is not None else 'n'}" if tris is not None and error is None else "fewer: along= goes with tris=, not error=", "fewer() before unwrap(), or m.copy(uv=None, n=None)")
        if len(along):
            if tris >= len(self.f):
                return self.copy()
            keep = 1. if keep is None else keep
        if saw := _sawn("fewer", self, _saws):
            _saws[saw] = (*_saws[saw], _whence()[1])
        if keep is None and (k.keys() - {"mat"} or error is not None or tris is None or not 4 <= tris < len(self.f) or self.uv is not None or self.n is not None):
            o = self.__getattr__("fewer")(**said_, **k)
            return self._eaten(o, o.__dict__.pop("_came", None))
        mat = k.pop("mat", None)
        if k or error is not None or tris is None:
            raise Wrong("fewer(keep=) takes tris=, how many are left, and mat=, no more" + (f": not {next(iter(k))}=" if k else ""))
        keep = None if keep is None else np.full(len(self.v), keep, np.float32) if np.ndim(keep) == 0 else np.asarray(keep, np.float32).reshape(-1)
        if keep is not None and len(keep) not in (len(self.v), len(self.f)):
            raise Wrong(f"keep= has {len(keep)} numbers", f"one for each of its {len(self.v)} points, or of its {len(self.f)} triangles")
        if keep is not None and len(keep) != len(self.v):
            of, keep = keep, np.full(len(self.v), -np.inf, np.float32)      # a point has the most that a triangle at it asks
            np.maximum.at(keep, self.f.reshape(-1), np.repeat(of, 3))
            keep[np.isinf(keep) & (keep < 0)] = 1
        a = _job("fewer", [{**self._arrays("mat"), **({} if keep is None else {"keep": keep}), **({"lines": along} if len(along) else {})}], tris=int(tris), mats=self.mats)
        o = _made({**a, "mats": self.mats}, [self], [self], mat, True, False)
        if len(along):
            e = a["arrays"]["lines"].astype(np.int64)
            o.lines = {n: e[e[:, 2] == i, :2] for i, n in enumerate(names)}
            # With hardly any left for all else, that is no form any more.
            some = self.v[np.linspace(0, len(self.v) - 1, min(len(self.v), 4000)).astype(np.int64)]
            off = float(np.percentile(ask("rays", path=npz(o=np.float32(some)), on=[o])["arrays"]["t"], 95))
            if len(o.f) > tris * 1.02 or off > .01 * float(np.linalg.norm(np.ptp(self.v, axis=0))):
                _shown({"wrong": [f"fewer: {int(tris)} triangles are too few for its lines, {sum(map(len, o.lines.values()))} edges long at the least: what lies between them is up to {off * 1e3:.2g} mm off. Fix: more triangles, fewer lines, or along= left out"]})
        if "at" in self.__dict__:
            o.at = o.carried(self.at)
        return self._eaten(o, a["arrays"]["from"].reshape(-1), keep is not None)

    def _eaten(self, o, came, kept=False):
        """o, fewer of this; and a word where a large loose part of it is no longer itself while many small ones hold the triangles: a ring cannot have fewer than some twenty.
        came: of each triangle the one it came of; kept: its maker said where they go."""
        if came is None or len(o.f) > .5 * len(self.f):
            return o
        _, to = np.unique(self.v, axis=0, return_inverse=True)
        f = to.reshape(-1)[self.f]
        part = np.unique(_pieces(f, int(to.max()) + 1)[f[:, 0]], return_inverse=True)[1].reshape(-1)
        if part.max() < 3:
            return o
        many, k, c = int(part.max()) + 1, np.repeat(part, 3), self.v[self.f.reshape(-1)]
        lo, hi = np.full((many, 3), np.inf), np.full((many, 3), -np.inf)
        for i in range(3):
            np.minimum.at(lo[:, i], k, c[:, i]), np.maximum.at(hi[:, i], k, c[:, i])
        long = np.linalg.norm(hi - lo, axis=1)
        large = [i for i in np.argsort(-long)[:8] if long[i] > .15 * np.linalg.norm(hi.max(0) - lo.min(0)) and (long < .25 * long[i]).sum() > 2]
        if not large:
            return o
        e = c.reshape(-1, 3, 3).astype(np.float64)
        n = np.cross(e[:, 1] - e[:, 0], e[:, 2] - e[:, 0])
        dice, says = np.random.default_rng(1), []
        has, had = (np.bincount(x, minlength=many) for x in (part[came[came < len(part)]], part))
        for i in large:
            if has[i] > .35 * len(o.f) * had[i] / len(part):       # it has its share: coarse, as asked
                continue
            at = np.flatnonzero(part == i)
            thick = abs(np.einsum("ij,ij->", n[at], e[at, 0] - lo[i])) / 3 / max(.5 * np.linalg.norm(n[at], axis=1).sum(), 1e-30)
            some = self.v[np.unique(self.f[dice.choice(at, min(len(at), 400), replace=False)])]
            a = ask("rays", path=npz(o=np.float32(some)), on=[o], far=float(long[i]))["arrays"]
            off = float(np.percentile(np.where(a["body"].reshape(-1) < 0, long[i], a["t"].reshape(-1)), 90))
            if off > (max(.02 * long[i], 2 * thick) if kept else max(.005 * long[i], .2 * thick)):
                says.append(f"{self.mats[self.mat[at[0]]]}, {long[i]:.2g} m long, near {np.round((lo[i] + hi[i]) / 2, 3).tolist()}, has {has[i]} triangles left of {had[i]} and is {'gone' if off > max(2 * thick, .02 * long[i]) else f'{off * 1e3:.2g} mm off'}")
        if says:
            o.told = _shown({**getattr(o, "told", {}), "wrong": [*getattr(o, "told", {}).get("wrong", ()), f"fewer: {'; '.join(says[:3])}: the {many - len(large)} smaller parts hold {len(o.f) - has[large].sum()} of the {len(o.f)}. "
                                                                f"Fix: fewer() of each by itself and then a + b, or more triangles"]})
        return o

    def _thinned(self, of, call):
        """Says which shapes of `of` are not on these fewer triangles: a lid that shuts needs points to do so."""
        for n in self.shapes:
            s = _two(of.shapes[n], n, len(of.v))[1]
            far = np.linalg.norm(s, axis=1)
            on = np.flatnonzero(far > .2 * far.max(initial=0))
            if not len(on):
                continue
            on = on[np.linspace(0, len(on) - 1, min(len(on), 3000)).astype(np.int64)]
            p = np.float32(of.v[on])
            p = np.concatenate([p, p[:1].repeat(-len(p) % 3, 0)])
            h = _job("hung", [self._arrays(), {"v": p, "f": np.arange(len(p), dtype=np.uint32).reshape(-1, 3)}], whole=False, strips=False)["arrays"]
            now = np.einsum("nk,nkj->nj", h["share"].reshape(-1, 3), self.shapes[n][1][np.asarray(self.f)[h["tri"].reshape(-1)]])[:len(on)]
            off, most_ = float(np.percentile(np.linalg.norm(now - s[on], axis=1), 90)), float(far.max())
            if off > .25 * most_:
                self._tell(f"{call}: its shape {n} goes up to {most_ * 1e3:.2g} mm, and on so few triangles there it is {off * 1e3:.2g} mm off. Fix: keep=1 + 7 * (np.abs(m.shapes[{n!r}]).reshape(-1, len(m.v), 3).max((0, 2)) > {.1 * most_:.2g}) in fewer(), or more triangles")

    def point_ways(self):
        """Which way the skin looks at each point, (n, 3), to move points along: m.v += m.point_ways() * heights[:, None]."""
        a, b, c = (self.v[self.f[:, k]].astype(np.float64) for k in range(3))
        n, w = np.zeros((len(self.v), 3)), np.cross(b - a, c - a)
        for k in range(3):
            for i in range(3):
                n[:, i] += np.bincount(self.f[:, k], w[:, i], len(n))
        return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-30)

    def _edge(self):
        """Its open edges as they go round, (k, 2) numbers of points, and the triangle at each."""
        a, b = self.f.T.reshape(-1).astype(np.int64), self.f[:, [1, 2, 0]].T.reshape(-1).astype(np.int64)
        _, e, many = np.unique(np.minimum(a, b) * len(self.v) + np.maximum(a, b), return_inverse=True, return_counts=True)
        i = np.nonzero(many[e.reshape(-1)] == 1)[0]
        if not len(i):
            raise Wrong("it has no open edge: it is closed", "an open sheet of your own, its triangles anticlockwise from its front")
        return np.stack([a[i], b[i]], 1), i % len(self.f)

    def crackle(self, thick, much=.5, shrink=.03, grain=None, across=1, pull=None, weak=None, starts=(), rough=.3, curl=.5, lost=0, rub=None, seed=1):
        """How a layer on this mesh cracks as it dries: paint, glaze, varnish, mud, lacquer, old hide. One crack after another, across the pull, until it ends on an older one at about a right angle; wide
        and old ones first, hair-thin ones last. c = m.crackle(.0006); o = c(maps["p"], maps["n"]): what you paint by, and it says what.
        thick: metres of the layer: the plates are some 4 to 8 times as wide. much: 0 the first few cracks .. 1 all it can. shrink: how much smaller it got: paint .03, mud .1, glaze .01: the width of cracks.
        grain: which way what is under it grows, (x, y, z); across: how hard that draws across itself, for 1 along: 2.5 the cracks go with the grain, .4 across it.
        pull: how hard it is drawn, 1 as usual, more where the sun stood, 0 no layer. weak: 0 to 1 where cracks begin. starts: nails, knots, dents they begin at: meshes, or places (k, 3).
        rough: how crooked. curl: how high rims lift, in thicknesses: mud .8, flaking paint .4, hide .1, glaze 0. lost: share of it that has fallen, first where plates are small and rub= (hands, feet, straps) is high.
        thick pull weak rub: one number, one by point, or f((n, 3)), and so grain, of ways (n, 3). Where the mesh ends or turns sharply the layer ends."""
        return _Crackle(self, thick, much, shrink, grain, across, pull, weak, starts, rough, curl, lost, rub, seed)

    def touched(self, by=(), hand=.012, source=None):
        """Where things touch this mesh, rub, drip and lie, to paint wear and dirt by: w = m.touched(by=[strap, rope]); o = w(maps["p"], maps["n"]): o.touch metres to the nearest of by=, other meshes where
        they lie: pressed, rubbed, dirty beside it. o.hand 0 .. 1: where a ball of radius hand= comes, as it rolls over all of them: a finger .008, a palm .03, the ground .2; what it cannot reach keeps its paint and
        its dirt. o.runs 0 .. 1: what comes down over it, rain, or with source= (places, or meshes: nails) what runs from there; o.lies: where that stays, Z up."""
        return _Touched(self, by, hand, source)

    def to_rim(self):
        """How far each point of an open sheet lies from its edge, (n,) metres: to raise a lip along it, rub it pale, break it. Points that lie in one place are to be one."""
        lines = self.right()._rims()
        d = np.maximum(strokes(_f64(self.v), [self.v[k] for k in lines]), 0)
        d[np.concatenate(lines)] = 0
        return d

    def by_line(self, name):
        """far, along, side, (n,) each: how many metres each point lies from a line of m.lines (a seam of tailored(), a line of ra.sheet()), how far along it the nearest place is, and
        1 or -1 for the two sides of it, 0 on it: the fold of a felled seam, its stitches, puckers, a rubbed edge. Baked by=, far * sign(side) is true near the line.
        name: one of them, a list of them, or edges (k, 2) of your own."""
        lines = self.__dict__.get("lines", {})
        if isinstance(name, str) and name not in lines:
            raise Wrong(f"by_line({name!r}): its lines are {', '.join(map(str, lines)) or 'none'}")
        if isinstance(name, (list, tuple)) and name and all(isinstance(x, str) for x in name):
            if lost := [x for x in name if x not in lines]:
                raise Wrong(f"by_line: {lost[0]!r} is none of its lines: {', '.join(map(str, lines)) or 'none'}")
            name = np.concatenate([lines[x] for x in name])
        e = np.asarray(lines[name] if isinstance(name, str) else name)
        if e.ndim != 2 or e.shape[1] != 2 or not len(e) or e.dtype.kind not in "iu" or e.min() < 0 or e.max() >= len(self.v):
            raise Wrong(f"by_line: a line is {e.shape} of {e.dtype}, and it is edges (k, 2), numbers of its {len(self.v)} points")
        near = {}
        for a, b in e.tolist():
            near.setdefault(a, []).append(b)
            near.setdefault(b, []).append(a)
        left, chains = {(min(a, b), max(a, b)) for a, b in e.tolist() if a != b}, []
        for x in sorted(near, key=lambda x: (len(near[x]) == 2, x)):       # ends first, then what closes
            for y in near[x]:
                if (min(x, y), max(x, y)) not in left:
                    continue
                line = [x]
                while True:
                    y = next((k for k in near[line[-1]] if (min(line[-1], k), max(line[-1], k)) in left), None)
                    if y is None or len(line) > 1 and len(near[line[-1]]) != 2:
                        break
                    left.discard((min(line[-1], y), max(line[-1], y)))
                    line.append(y)
                chains.append(line)
        v, n = self.v.astype(np.float64), self.point_ways()
        d, which, at, _ = strokes(v, [v[c] for c in chains], where=True)
        far_, along, side = np.maximum(d, 0).astype(np.float64), np.zeros(len(v)), np.zeros(len(v))
        for i, c in enumerate(chains):
            on = np.flatnonzero(which == i)
            p = v[c]
            far = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
            k = np.clip(np.floor(at[on]).astype(np.int64), 0, len(c) - 2)
            to = p[k] + (p[k + 1] - p[k]) * (at[on] - k)[:, None]
            along[on] = np.interp(at[on], np.arange(len(c)), far)
            side[on] = np.where(np.einsum("ij,ij->i", v[on] - to, np.cross(n[np.asarray(c)[k]], p[k + 1] - p[k])) < 0, -1, 1)
        far_[np.unique(e)] = side[np.unique(e)] = 0
        return far_, along, side

    def grown(self, skin):
        """How hard parts grow out of living skin: claws, teeth, horns, scales, one or many in one mesh, their roots under the skin. skin: the field they stand in, or by point how far out of it each lies.
        o.root, by point: metres along its surface from the line where it leaves the skin, below 0 under it: what lies in layers goes across by it. o.free: metres on to its free end, the point or the thin
        edge ahead. o.foot, (n, 3): where on that line it grew from, alike all along its way: what runs lengthwise. o.lines: the lines, (k, 3) each, closed: skin = ra.carve(skin, lo, hi).rim(o.lines, at=, high=, much=)
        raises a gum, a fold, a quick round them. o.piece: which part each point is of. Of a mesh as fine as these are to be; onto its pictures by bake(by={"root": o.root, "foot": o.foot})."""
        v, one, to = np.unique(self.v.astype(np.float64), axis=0, return_index=True, return_inverse=True)     # one point where corners meet
        f = to.reshape(-1)[self.f]
        f = f[(f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 2] != f[:, 0])]
        if callable(skin):
            d = _asks("grown", skin, 0, 0)[0](v)
        else:
            d = _numbers("grown", "skin", skin)
            if d.shape != (len(self.v),):
                raise Wrong(f"grown: skin is {d.shape}, and it is a field, or a number for each of its {len(self.v)} points", "lambda p: ..  what through(), melt() and carve() give")
            d = d[one]
        d = np.where(d == 0, 1e-12, d)
        # ---- the line: a piece of it in each triangle that goes through the skin, its ends on the sides, where the field says
        e, side = np.unique(np.sort(np.stack([f, np.roll(f, -1, 1)], -1).reshape(-1, 2), 1), axis=0, return_inverse=True)
        side = side.reshape(-1, 3)
        cut = (d[e[:, 0]] < 0) != (d[e[:, 1]] < 0)
        no = np.full(len(e), -1)
        no[cut] = np.arange(cut.sum())
        a, b = v[e[cut, 0]], v[e[cut, 1]]
        x, y, t = d[e[cut, 0]], d[e[cut, 1]], np.zeros(cut.sum())
        lo, hi = np.zeros(len(t)), np.ones(len(t))
        for _ in range(12 if callable(skin) and len(t) else 1):
            t = np.clip(lo + (hi - lo) * x / np.where(x == y, 1, x - y), lo + .05 * (hi - lo), hi - .05 * (hi - lo)) if callable(skin) else x / (x - y)
            if callable(skin):
                z = np.asarray(skin(np.float32(a + (b - a) * t[:, None])), np.float64)
                near = (z < 0) == (x < 0)
                lo, hi, x, y = np.where(near, t, lo), np.where(near, hi, t), np.where(near, z, x), np.where(near, y, z)
        p = a + (b - a) * t[:, None]
        on = np.flatnonzero(cut[side].any(1))
        ends = no[side[on]]
        ends = np.stack([ends.max(1), np.where(ends < 0, 1 << 60, ends).min(1)], 1)
        # ---- what hangs together
        piece = np.arange(len(v))
        while True:
            low, was = piece[f].min(1), piece.copy()
            np.minimum.at(piece, f.reshape(-1), np.repeat(low, 3))
            piece = piece[piece]
            if (piece == was).all():
                break
        piece = np.unique(piece, return_inverse=True)[1].reshape(-1)
        has = np.zeros(piece.max() + 1, bool)
        has[piece[f[on, 0]]] = True
        used = np.zeros(len(v), bool)
        used[f] = True
        wrong = []
        if bare := [i for i in np.unique(piece[used]) if not has[i]]:
            out = [i for i in bare if d[piece == i].min() > 0]
            i = (out or bare)[0]
            far = np.abs(d[piece == i])
            k = np.flatnonzero(piece == i)[far.argmin()]
            wrong.append(f"grown: {len(bare)} of {len(np.unique(piece[used]))} parts {'do not come to the skin' if i in out else 'lie wholly under the skin'}, the one at {v[k].round(4).tolist()} by {far.min() * 1e3:.2g} mm: "
                         f"no root is known of {'it' if len(bare) == 1 else 'them'}. Fix: set it {'deeper' if i in out else 'further out'}")
        if not len(on):
            raise Wrong(wrong[0].split(" Fix:")[0] if wrong else "grown: it has no triangles", "its root under the skin, the rest out of it: a field below 0 inside")
        # ---- how far along the surface, from triangle to triangle as a wave goes, with where it began
        root, foot = np.full(len(v), np.inf), np.zeros((len(v), 3))
        a, b = p[ends[:, 0]], p[ends[:, 1]]
        for k in range(3):
            i, to_b = f[on, k], b - a
            u = np.clip(((v[i] - a) * to_b).sum(1) / np.maximum((to_b * to_b).sum(1), 1e-30), 0, 1)[:, None]
            q = a + to_b * u
            far = np.linalg.norm(v[i] - q, axis=1)
            by = np.lexsort((far, i))
            by = by[np.r_[True, np.diff(i[by]) > 0]]
            by = by[far[by] < root[i[by]]]
            root[i[by]], foot[i[by]] = far[by], q[by]
        c = np.concatenate([f, f[:, [1, 2, 0]], f[:, [2, 0, 1]]])          # each corner by the two before it
        c = c[has[piece[c[:, 0]]]]
        A, B, C = c.T
        to_b, to_c = v[B] - v[A], v[C] - v[A]
        long = np.maximum(np.linalg.norm(to_b, axis=1), 1e-30)
        s0 = (to_c * to_b).sum(1) / long
        high = np.sqrt(np.maximum((to_c * to_c).sum(1) - s0 * s0, 0))
        new = np.zeros(len(v), bool)
        new[f[on]] = True
        for _ in range(20000):
            k = np.flatnonzero(new[A] | new[B])
            if not len(k):
                break
            x, y, l = root[A[k]], root[B[k]], long[k]
            with np.errstate(invalid="ignore"):
                g = np.clip(np.where(np.isinf(x), -1, np.where(np.isinf(y), 1, (y - x) / l)), -1, 1)
            u = np.clip(s0[k] - high[k] * g / np.sqrt(np.maximum(1 - g * g, 1e-12)), 0, l)
            u = np.where(np.isinf(x), l, np.where(np.isinf(y), 0, u))
            w = u / l
            z = np.where(w >= 1, y, np.where(w <= 0, x, x + np.where(np.isinf(x) | np.isinf(y), 0, g) * u)) + np.hypot(high[k], u - s0[k])
            to_ = C[k]
            less = z < root[to_] - 1e-7 * l
            k, z, w, to_ = k[less], z[less], w[less, None], to_[less]
            by = np.lexsort((z, to_))
            by = by[np.r_[True, np.diff(to_[by]) > 0]] if len(by) else by
            new[:] = False
            new[to_[by]] = True
            was = foot[A[k[by]]] * (1 - w[by]) + foot[B[k[by]]] * w[by]
            root[to_[by]], foot[to_[by]] = z[by], was
        root[np.isinf(root)] = np.nan
        root = np.where(d < 0, -root, root)
        # ---- on to the free end: uphill from point to point as far as it goes
        e = e[has[piece[e[:, 0]]]]
        a, b = np.concatenate([e, e[:, ::-1]]).T
        rise = (root[b] - root[a]) / np.maximum(np.linalg.norm(v[b] - v[a], axis=1), 1e-30)
        by = np.lexsort((-rise, a))
        by = by[np.r_[True, np.diff(a[by]) > 0]]
        up = np.arange(len(v))
        up[a[by]] = np.where(rise[by] > 0, b[by], a[by])
        top = np.where(np.isnan(root), -np.inf, root)
        highest = np.arange(len(v))
        for _ in range(4):          # past a dent of the way: the highest within four points of where it ends
            z = top[highest]
            o = np.lexsort((-z[b], a))
            o = o[np.r_[True, np.diff(a[o]) > 0]]
            highest[a[o]] = np.where(z[b[o]] > z[a[o]], highest[b[o]], highest[a[o]])
        end = up == np.arange(len(v))
        up[end] = highest[end]
        while (up != up[up]).any():
            up = up[up]
        end = root[up]
        many = np.maximum(np.bincount(a, minlength=len(v)), 1)
        for _ in range(12):
            end = .5 * end + .5 * np.bincount(a, end[b], len(v)) / many
        o = types.SimpleNamespace(root=root, free=np.maximum(end - root, 0), foot=foot, piece=piece)
        for k, x in o.__dict__.items():
            setattr(o, k, x[to.reshape(-1)])
        # ---- the pieces of the line end to end
        near = {}
        for x, y in ends.tolist():
            near.setdefault(x, []).append(y)
            near.setdefault(y, []).append(x)
        o.lines = []
        while near:
            line = [next((k for k, x in near.items() if len(x) == 1), next(iter(near)))]
            while near.get(line[-1]):
                x, y = line[-1], near[line[-1]].pop()
                near[y].remove(x)
                if not near[x]:
                    del near[x]
                line.append(y)
            near.pop(line[-1], None)
            if len(line) > 3:
                o.lines.append(p[line])
        o.told = _shown({"wrong": wrong}) if wrong else {}
        return o

    def _rims(self):
        """Its open edges end to end, as numbers of points: as few lines as may be; one that closes ends where it began."""
        e, _ = self._edge()
        to, lines, left = dict(e.tolist()), [], dict.fromkeys(e[:, 0].tolist())
        starts = [x for x in to if x not in set(to.values())] + list(to)
        for x in starts:
            if x not in left:
                continue
            line = [x]
            while line[-1] in left:
                del left[line[-1]]
                line.append(to[line[-1]])
            lines.append(line)
        return lines

    def plate(self, t, rim=None, steps=6):
        """Your open sheet as a closed plate t thick, behind its front; its edge round, over it by t / 2, or rolled up to a bead of radius rim=, in so many steps. What you
        have by the sheet's points goes along: p.carried(x), as p.carried(m.to_rim()). p.side by point: 1 front, 0 rim, -1 back."""
        m, r = self.right(), t / 2 if rim is None else float(rim)
        if not 0 < t < 1e3 or not t / 2 <= r < 1e3:
            raise Wrong(f"plate(t={t!r}, rim={rim!r}): metres, over 0, and a rim no thinner than half of t")
        _fits("plate: t" if rim is None else "plate: rim", r if rim is not None else t, m.v, "the sheet")
        e, at = m._edge()
        n, v, many = m.point_ways(), m.v.astype(np.float64), len(m.v)
        k = np.unique(e)
        no = np.full(many, -1)
        no[k] = np.arange(len(k))
        # Out of the sheet and along it, at each point of its edge.
        way = np.cross(v[e[:, 1]] - v[e[:, 0]], np.cross(v[m.f[at, 1]] - v[m.f[at, 0]], v[m.f[at, 2]] - v[m.f[at, 0]]))
        way /= np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-30)
        out = np.stack([np.bincount(no[e].T.reshape(-1), np.tile(way[:, i], 2), len(k)) for i in range(3)], 1)
        out -= n[k] * np.einsum("ij,ij->i", out, n[k])[:, None]
        out /= np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-30)
        # A circle through both faces' edges, gone round outside from the front to the back.
        far, steps = np.sqrt(max(r * r - t * t / 4, 0)), max(int(steps), 2)
        from_ = np.pi - np.arcsin(min(t / 2 / r, 1)) if far else np.pi / 2
        a = np.linspace(from_, -from_, steps + 1)[1:-1]
        ring = [(v[k] - n[k] * t / 2 + out * far + out * r * np.cos(x) + n[k] * r * np.sin(x)) for x in a]
        rows = [k, *(2 * many + i * len(k) + np.arange(len(k)) for i in range(len(ring))), k + many]
        f = [m.f, m.f[:, ::-1] + many]
        for x, y in zip(rows, rows[1:]):
            p, q = no[e[:, 0]], no[e[:, 1]]
            f += [np.stack([x[q], x[p], y[p]], 1), np.stack([x[q], y[p], y[q]], 1)]
        of = np.concatenate([np.arange(many), np.arange(many), *[k] * len(ring)])
        o = Mesh(np.concatenate([v, v - n * t, *ring]), np.concatenate(f), c=None if m.c is None else m.c[of], mat=np.concatenate([m.mat, m.mat, *[m.mat[at]] * (2 * len(rows) - 2)]), mats=m.mats)
        o.whence, o.looks = (np.repeat(of[:, None], 3, 1), np.tile([1., 0, 0], (len(of), 1))), dict(m.looks)
        o._has(m, *o.whence)
        if m.uv is not None:
            # The back has the front's own; the rim goes on from the edge by how far it is round it, as cloth turned in does.
            c = m.f[at] == e[:, :1]
            a = m.uv[at, c.argmax(1)]
            b = m.uv[at, (m.f[at] == e[:, 1:]).argmax(1)]
            w = np.stack([b[:, 1] - a[:, 1], a[:, 0] - b[:, 0]], 1)
            long = np.linalg.norm(v[e[:, 1]] - v[e[:, 0]], axis=1)[:, None]
            w = np.where(long > 1e-9, w / np.maximum(long, 1e-9), 0)
            turn = m.uv[at]
            w *= np.where((turn[:, 1, 0] - turn[:, 0, 0]) * (turn[:, 2, 1] - turn[:, 0, 1]) - (turn[:, 1, 1] - turn[:, 0, 1]) * (turn[:, 2, 0] - turn[:, 0, 0]) < 0, -1, 1)[:, None]
            step, uv = r * 2 * from_ / steps, [m.uv, m.uv[:, ::-1]]
            for i in range(len(rows) - 1):
                x, y = w * step * i, w * step * (i + 1)
                uv += [np.stack([b + x, a + x, a + y], 1), np.stack([b + x, a + y, b + y], 1)]
            o.uv = np.concatenate(uv).astype(np.float32)
        o.side = np.concatenate([np.ones(many), -np.ones(many), np.zeros(len(ring) * len(k))])
        if says := _plated(m, t):
            _shown({"wrong": says})
        if "lines" in self.__dict__:
            o.lines = {n: x.copy() for n, x in self.lines.items()}
        if "at" in self.__dict__:
            o.at = self.at[of]
        return o

    def outward(self):
        """A copy whose triangles look the way their neighbours do, each closed body outward and an open sheet as most of it did; uv, n and all else go with those turned."""
        self.right()
        many = len(self.f)
        # One point where corners meet, or lie as near as sums come out: a tube's seam at 0 and at a whole turn is no edge. Rounded twice, half a step apart, so that no two fall to either side of a step.
        v, same = _f64(self.v) / max(float(np.ptp(self.v, axis=0).max()) * 1e-6, 1e-12) if many else _f64(self.v), []
        for by in (0, .5):
            _, first, to = np.unique(np.floor(v + by + .25), axis=0, return_index=True, return_inverse=True)
            same.append(first[to.reshape(-1)])
        f = _pieces(np.stack([np.arange(len(v)), *same], 1), len(v))[self.f].astype(np.int64)
        a, b = f.T.reshape(-1), f[:, [1, 2, 0]].T.reshape(-1)
        _, e, k = np.unique(np.minimum(a, b) * len(self.v) + np.maximum(a, b), return_inverse=True, return_counts=True)
        k = np.where(a == b, 0, k[e.reshape(-1)])
        # Of an edge with just two triangles both are in one piece: as they lie, or one of them turned.
        i = np.argsort(np.where(k == 2, e.reshape(-1), len(e)), kind="stable")[:(k == 2).sum()].reshape(-1, 2)
        p, q, same = i[:, 0] % many, i[:, 1] % many, a[i[:, 0]] != a[i[:, 1]]
        # Each triangle twice, as it is and turned: what hangs together with one of the two has the same number.
        one = np.concatenate([p, p + many])
        two = np.where(np.tile(same, 2), np.concatenate([q, q + many]), np.concatenate([q + many, q]))
        no = np.arange(2 * many)
        while True:
            x, y = no[one], no[two]
            if (x == y).all():
                break
            np.minimum.at(no, np.maximum(x, y), np.minimum(x, y))
            while (no[no] != no).any():
                no = no[no]
        piece, turn = np.minimum(no[:many], no[many:]), no[:many] > no[many:]
        w = _f64(self.v)[self.f]
        w = w - (np.stack([np.bincount(piece, w[:, :, j].mean(1), many) for j in range(3)], -1) / np.maximum(np.bincount(piece, minlength=many), 1)[:, None])[piece][:, None]
        full = np.bincount(piece, np.einsum("ij,ij->i", w[:, 0], np.cross(w[:, 1], w[:, 2])) * np.where(turn, -1, 1), many)
        is_open = np.bincount(np.tile(piece, 3), k % 2, many) > 0
        turn ^= np.where(is_open, np.bincount(piece, turn, many) * 2 > np.bincount(piece, minlength=many), full < 0)[piece]
        turn &= no[:many] != no[many:]      # a band with one side only has no outside
        o = self.copy()
        o.f = np.where(turn[:, None], self.f[:, ::-1], self.f)
        for name in ("uv", "n", "t", "one"):
            x = self.__dict__.get(name)
            if x is not None:
                setattr(o, name, np.where(turn.reshape(-1, *[1] * (x.ndim - 1)), x[:, ::-1], x))
        if o.n is not None:
            # Ways of its own that look into it now were made of the triangle as it lay.
            v = o.v[o.f]
            into = turn & (np.einsum("ij,ij->i", o.n.sum(1), np.cross(v[:, 1] - v[:, 0], v[:, 2] - v[:, 0])) < 0)
            o.n = np.where(into[:, None, None], -o.n, o.n)
            if o.__dict__.get("t") is not None:
                o.t = np.where(into[:, None, None], o.t * np.float32([1, 1, 1, -1]), o.t)
        return o

    # ---- jobs of its own
    def settled(self, on=(), **options):
        """This mesh as cloth, fallen on meshes, one or a list: the same points in the same order; thick= and finer= add more behind them (finer=1 cuts each triangle in 4, 2 in 16), and o.carried(x) gives yours by the points of what comes. By point (pin= numbers of points; slack stiff weight press packed hold: an array,
        or one number for all), and fabric= rough=True floor= thick= .. as spec("settle") has them; told["wrong"] is where it went wrong.
        hold= folds the form you made where it lies: slack=.1 (a tenth more cloth each way; of a tube, a sleeve, (.3, .05): so much longer than the middle of it lies, and wider round it, as if cut straight; trousers too; of a coat with its sleeves way= (n, 3) says by point which way is along), hold= .04 loose, .3 nearer your form, .6 under a strap, 1 fixed; gravity=.3 nearer it still;
        stiff= .1 thin, 1 cotton, 10 thick. Gathers: rest= the flat piece in metres, by point or by corner (m, 3, 2), 1.5 to 3 times as wide as the edge it is pinned to;
        folds=24 lays so many across it first, which stay. crease=1: the folds of your own form stay, .5 half.
        to={point: (x, y, z)}: pulled there as it falls, and held: a corner hauled to its cleat. tie=[(at, way, r), ..]: each closes round the line through at along way, over what was laid
        within 3 r of it, to r or as near as there is room; (at, way, r, wide, reach) says how wide it is and from how far it takes hold. gravity=(x, y, z): the way it pulls, where all of it leans."""
        on = [on] if isinstance(on, Mesh) else list(on)
        haul, tie = options.pop("to", None), options.pop("tie", None)
        by = {k: np.atleast_1d(np.asarray(v)) for k, v in options.items() if isinstance(v, np.ndarray) or k in ("pin", "seams", "cords", "tight", "slack", "stiff", "weight", "press", "packed", "rest", "way", "hold", "crease")}
        if haul is not None:
            if not isinstance(haul, dict) or not haul or any(np.shape(p) != (3,) for p in haul.values()):
                raise Wrong("settled: to= is no points and places", "{number of a point: (x, y, z), ..}, where each is pulled to")
            by |= {"haul": np.array(list(haul), np.int64), "haul_to": np.array(list(haul.values()), np.float64)}
        if tie is not None:
            tie = [tie] if len(tie) > 2 and np.ndim(tie[2]) == 0 else tie
            try:
                by["ties"] = np.array([[*at, *way, r, *(more + [r, 3 * r][len(more):])] for at, way, r, *more in tie], np.float64).reshape(-1, 9)
            except (TypeError, ValueError):
                raise Wrong("settled: tie= is no list of ties", "[((x, y, z), (1, 0, 0) along what it goes round, r), ..]: metres; then how wide it is, and from how far it takes hold") from None
        if "rest" in by and len(self.f) and (flat := by["rest"][self.f] if by["rest"].shape == (len(self.v), 2) else by["rest"] if by["rest"].shape == (len(self.f), 3, 2) else None) is not None:
            long, cut = (np.linalg.norm(np.diff(_f64(x), axis=1), axis=2) for x in (self.v[self.f], flat))
            much = float(np.median(cut[long > 0] / long[long > 0])) if (long > 0).any() else 1
            if much > 12:       # a hundred times as much cloth never comes to rest
                raise Wrong(f"settled: rest= is cut {much:.3g} times as large as the cloth is laid, and for gathers it is 1.5 to 3 times as wide", "metres: rest / 100 if they are centimetres, rest / 1000 if millimetres")
        times = options.get("finer")
        if isinstance(times, (int, np.integer)) and 0 < times <= 3 and (many := len(self.v) * 4 ** int(times) * (2 if options.get("thick") else 1)) > 200000:
            _say(f"settled: finer={times} cuts each triangle in {4 ** int(times)}: its {len(self.v):,} points come out as about {many:,}, and all you make of it carries them")
        a = ask("settle", path=npz(**self._arrays(), **by), on=on, **{k: v for k, v in options.items() if k not in by})
        of = a["arrays"]
        o = self.copy(v=of["v"], n=None)
        if len(of["f"]) != len(self.f):         # finer= and thick= make more of them
            o = Mesh(of["v"], of["f"], uv=of.get("uv"), mat=self.mat[of["of"].reshape(-1)], mats=self.mats)
            o.whence, o.looks, o.side = (of["from"].astype(np.int64), of["share"]), dict(self.looks), of["side"].reshape(-1)
            o._has(self, *o.whence)
            if self.c is not None:
                o.c = np.rint(o.carried(self._shades())).astype(np.uint8)
            if "lines" in self.__dict__:
                o.lines = dict(self.lines)
        else:
            many = np.arange(len(self.v))
            o.whence = np.repeat(many[:, None], 3, 1), np.tile([1., 0, 0], (len(many), 1))
        said = {k: a[k] for k in ("wrong", "s") if k in a}
        drawn = _drawn_out(o.v, o.f, o.uv) if o.uv is not None and not said.get("wrong") else None      # what went wrong before is its cause
        if drawn and "rest" in by:          # was it cut so? Then no fall did it, and the two plans differ.
            cut, f = by["rest"], self.f.reshape(-1)
            if cut.shape == (len(self.f), 3, 2):
                _, f, to = np.unique(np.c_[f, cut.reshape(-1, 2)], axis=0, return_index=True, return_inverse=True)
                cut, whose, f = cut.reshape(-1, 2)[f], self.f.reshape(-1)[f], to.reshape(-1)
            else:
                whose = np.arange(len(self.v))
            if cut.shape == (len(whose), 2) and (was := _drawn_out(np.c_[cut, np.zeros(len(cut))], f.reshape(-1, 3), self.uv)):
                at = int(whose[was["point"]])
                drawn = {"what": f"at {[round(float(x), 3) for x in self.v[at]]}, as it was laid, rest= cuts the cloth {was['what'].split('the cloth is ', 1)[1].split('. Fix', 1)[0]}. Fix: rest= and uv from one plan", "point": at}
        if drawn:
            said["wrong"] = [drawn]
        o.told = _shown(said)
        return o

    def tailored(self, seams, along=(0, 0, 1)):
        """This form as cloth cut and sewn: opened along seams, each piece laid flat, its own threads straight. seams={"armhole": f, "under": (f, where)}: a seam runs where f, a function of
        (n, 3) places or a number a point, is 0, and only where `where` is over 0. A tube wants one that opens it from edge to edge. along: the way the threads run, one, or f(p): (n, 3).
        A copy, its triangles cut clean along the seams, with uv: metres on the flat piece, v along the threads, pieces side by side; piece by triangle; lines, edges (k, 2) by seam. Then
        o.settled(rest=o.uv, ..) falls as such cloth does, and weave, stripes and stitches painted by uv run as cut cloth has them. told["wrong"]: what is too round to be cut without a dart."""
        self.right()
        if not isinstance(seams, dict):
            raise Wrong(f"tailored: seams is a {type(seams).__name__}", 'by name: {"side": lambda p: p[:, 1], "under": (f, where)}')
        v, f = self.v.astype(np.float64), self.f.astype(np.int64)
        _, one, to = np.unique(v, axis=0, return_index=True, return_inverse=True)       # a point of its own for each side of a cut in a picture: sewn here
        f, v = to.reshape(-1)[f], v[one]
        ok = (f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 2] != f[:, 0])
        f, of = f[ok], np.flatnonzero(ok)
        corners, share = np.repeat(one[:, None], 3, 1), np.tile([1., 0, 0], (len(one), 1))
        names, by = list(seams), []

        def told(name, x, v=v):
            x = np.asarray(x(v) if callable(x) else np.asarray(x)[one] if np.ndim(x) else np.full(len(v), x), np.float64)
            if x.shape != (len(v),) or not np.isfinite(x).all():
                raise Wrong(f"tailored: {name} gives {x.shape}{'' if np.isfinite(x).all() else ', some of it no number'}, and it is a number for each of its {len(self.v)} points")
            return x
        both = {}
        for n in names:
            x = seams[n] if isinstance(seams[n], tuple) else (seams[n], 1.)
            if len(x) != 2:
                raise Wrong(f"tailored: seam {n} is f, or (f, where)")
            both[n] = x
            by += [told(n, x[0]), told(n, x[1])]
        by = np.stack(by, 1) if by else np.zeros((len(v), 0))
        on = np.zeros((len(v), len(names)), bool)
        for i in range(len(names)):
            if i and callable(both[names[i]][0]):       # there are more points now, and some lie elsewhere
                by[:, 2 * i] = told(names[i], both[names[i]][0], v)
            g = by[:, 2 * i].copy()
            e = np.unique(np.sort(np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]]), 1), axis=0, return_counts=True)
            e, rim = e[0], e[1] == 1
            # A point that the seam all but meets goes onto it, along that edge: no slivers.
            t = np.abs(g[e]) / np.maximum(np.abs(g[e]).sum(1), 1e-300)[:, None]
            open_ = np.zeros(len(v), bool)
            open_[e[rim]] = True
            for k in (0, 1):
                j = np.flatnonzero((g[e[:, 0]] * g[e[:, 1]] < 0) & (t[:, k] < .22) & ~on[e[:, k]].any(1) & (rim | ~open_[e[:, k]]))
                j = j[np.argsort(-t[j, k])]
                a, b, w = e[j, k], e[j, 1 - k], t[j, k][:, None]
                last = np.zeros(len(v), np.int64)
                last[a] = np.arange(len(a))
                j = last[a] == np.arange(len(a))
                a, b, w = a[j], b[j], w[j]
                v[a], by[a] = v[a] + (v[b] - v[a]) * w, by[a] + (by[b] - by[a]) * w
                g[a] = 0
            g[np.abs(g) < 1e-9 * max(np.abs(g).max(), 1e-300)] = 0
            by[g == 0, 2 * i] = 0
            cut = np.flatnonzero(g[e[:, 0]] * g[e[:, 1]] < 0)
            a, b = e[cut].T
            w = (g[a] / (g[a] - g[b]))[:, None]
            new, many = np.full(len(e), -1), len(v)
            new[cut] = many + np.arange(len(cut))
            # What the new points are made of, as shares of the old ones': six corners at the most, and the three that matter most of them.
            c, s_ = np.concatenate([corners[a], corners[b]], 1), np.concatenate([share[a] * (1 - w), share[b] * w], 1)
            k = np.argsort(-s_, 1, kind="stable")[:, :3]
            c, s_ = np.take_along_axis(c, k, 1), np.take_along_axis(s_, k, 1)
            corners, share = np.concatenate([corners, c]), np.concatenate([share, s_ / s_.sum(1, keepdims=True)])
            v, by = np.concatenate([v, v[a] * (1 - w) + v[b] * w]), np.concatenate([by, by[a] * (1 - w) + by[b] * w])
            on = np.concatenate([on, on[a] & on[b]])
            by[many:, 2 * i] = 0
            on[:, i] |= by[:, 2 * i] == 0
            g = by[:, 2 * i]
            key = lambda x, y: np.searchsorted(e[:, 0] * many + e[:, 1], np.minimum(x, y) * many + np.maximum(x, y))
            sign = np.sign(g[f])
            two = (sign.max(1) > 0) & (sign.min(1) < 0)
            keep, x, q, src = f[~two], f[two], sign[two], of[two]
            flat = (q == 0).any(1)
            # The corner on the line first; else the one alone on its side.
            first = np.where(flat, (q == 0).argmax(1), (q == -np.sign(q.sum(1))[:, None]).argmax(1)) if len(q) else np.zeros(0, int)
            a, b, c = (x[np.arange(len(x)), (first + r) % 3] for r in range(3))
            p = new[key(b[flat], c[flat])]
            y, z = new[key(a[~flat], b[~flat])], new[key(a[~flat], c[~flat])]
            A, B, C = a[~flat], b[~flat], c[~flat]
            f = np.concatenate([keep, np.stack([a[flat], b[flat], p], 1), np.stack([a[flat], p, c[flat]], 1), np.stack([A, y, z], 1), np.stack([y, B, C], 1), np.stack([y, C, z], 1)])
            of = np.concatenate([of[~two], src[flat], src[flat], *[src[~flat]] * 3])
        e = np.unique(np.sort(np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]]), 1), axis=0)
        lines = {}
        for i, n in enumerate(names):
            x = e[on[e, i].all(1)]
            w = both[n][1]
            lines[n] = x[(told(n, w, v[x].mean(1)) if callable(w) and len(x) else by[x, 2 * i + 1].sum(1)) > 0]
        lost = [n for n, x in lines.items() if not len(x)]
        if lost:
            raise Wrong(f"tailored: seam {', '.join(map(str, lost))} is nowhere on it: its function is not 0 there" if not on[:, names.index(lost[0])].any() else f"tailored: seam {', '.join(map(str, lost))}: where= is not over 0 anywhere on it")
        way = np.asarray(along(v[f].mean(1)) if callable(along) else along, np.float64)
        if way.shape not in ((3,), (len(f), 3)) or not np.isfinite(way).all():
            raise Wrong(f"tailored: along is {way.shape}, and it is one way (3,), or a function of (n, 3) places that gives (n, 3)")
        r = _job("tailored", [{"v": v.astype(np.float32), "f": f.astype(np.uint32), "along": np.broadcast_to(way, (len(f), 3)).astype(np.float32), **({"cut": np.concatenate(list(lines.values())).astype(np.uint32)} if lines else {})}])
        o = Mesh(v.astype(np.float32), f, uv=r["arrays"]["uv"], mat=self.mat[of], mats=self.mats)
        o.piece, o.pull, o.lines, o.whence, o.looks = r["arrays"]["piece"].reshape(-1).astype(np.int64), r["arrays"]["pull"].reshape(-1), lines, (corners, share), dict(self.looks)
        o._has(self, *o.whence)
        o.c = None if self.c is None else np.rint(o.carried(self._shades())).astype(np.uint8)
        o.told = _shown({k: r[k] for k in ("wrong",) if k in r})
        return o

    def taut(self, through, wide=.03, deep=None, spread=None, closed=False, on=(), gap=.0005, step=None):
        """A strap or cord drawn tight on this mesh (and those of on=) between places it goes through: held at the first and the last, straight over hollows. Its line, evenly apart: p its
        underside, n the way out, along, off how far it is over the cloth, press how hard (1 / radius: times the pull in N and by wide, N/m2). By point of this mesh: into (n, 3), how far
        it is pressed in, deep= where it presses hardest, spread= beside it (v + into is the cloth under it); under 0 or 1. The strap's own form is yours: along p and n. An open sheet in
        on= may look either way. told["wrong"]: where it hangs off, lies within something or passes a place by."""
        a = _job("taut", [x._arrays() for x in (self, *([on] if isinstance(on, Mesh) else on))], through=np.asarray(through, float).tolist(), wide=wide, deep=deep, spread=spread, closed=closed, gap=gap, step=step)
        # A place may stand off, to say which way round; not by more than all there is, from end to end.
        box = np.array([(x.v.min(0), x.v.max(0)) for x in (self, *([on] if isinstance(on, Mesh) else on)) if len(x.v)], np.float64)
        p, size = np.asarray(through, np.float64), np.linalg.norm(box[:, 1].max(0) - box[:, 0].min(0))
        off = np.linalg.norm(np.maximum(np.maximum(box[:, :1] - p, p - box[:, 1:]), 0), axis=2).min(0)
        if off.max() > size:
            a["wrong"] = [*a.get("wrong", ()), f"taut: place {off.argmax()} of through=, {p[off.argmax()].round(3).tolist()}, is {off.max():.3g} m off all it is to lie on, which is {size:.3g} m from end to end. Fix: places on the skin, in metres"]
        return types.SimpleNamespace(**a["arrays"], long=a["long"], told=_shown({k: a[k] for k in ("wrong",) if k in a}))

    def unwrap(self, size=1024, margin=None, dense=None, along=None):
        """A place in one picture for every triangle: a copy with uv, and piece, which piece of the picture each is in. dense (m,): how many times finer.
        Cut where it is shaded hard: at n, or by more than 50 degrees; an edge too small to be cut at is shaded round once a normal is baked for it, else a line runs along it.
        along: which way the grain of wood, straw or brushed steel runs, (3,), or one a triangle or point: as many pixels, 1.7 times finer across it and as much longer along it."""
        a = self._arrays("n")
        if along is not None:
            w = np.asarray(along, np.float32)
            if w.shape == self.v.shape and len(self.v) != len(self.f):
                w = w[self.f]
                w = (w * np.where((w * w[:, :1]).sum(-1, keepdims=True) < 0, -1, 1)).sum(1)
            if w.shape not in ((3,), (len(self.f), 3)) or not np.isfinite(w).all() or not w.any():
                raise Wrong(f"unwrap: along is {'nothing but zeros, or no numbers' if w.shape in ((3,), (len(self.f), 3)) else f'of shape {w.shape}'}", f"(0, 1, 0) for a grain that runs along y, or a way for each of {len(self.f)} triangles or {len(self.v)} points")
            a["along"] = np.broadcast_to(w, (len(self.f), 3))
        if dense is not None:
            a["dense"] = np.broadcast_to(np.asarray(dense, np.float32), (len(self.f),))
        r = _job("unwrap", [a], size=size, margin=margin)
        o = self.copy(uv=r["arrays"]["uv"], piece=r["arrays"]["piece"].reshape(-1).view(np.int32))
        o.one, o.soft = _uncut(o, self.n if self.n is not None else r["arrays"]["n"]), False
        o.told = _shown({k: r[k] for k in ("pieces", "coverage", "stretch", "px_per_m", "wrong") if k in r})
        return o

    def normals(self, sharp=50):
        """A copy with n, (m, 3, 3), by corner, edges sharper than so many degrees left sharp: before a bake, which is made for them; and with uv also t, tangents (m, 3, 4) as engines make them."""
        r = _job("normals", [self._arrays()], sharp=sharp)
        o = self.copy(n=_round(self, r["arrays"]["n"]) if self.__dict__.get("soft") else r["arrays"]["n"], t=r["arrays"].get("t"))
        if "wrong" in r:
            o.told = {**o.told, "wrong": [*o.told.get("wrong", ()), *_shown(r)["wrong"]]}
        return o

    def bake(self, high=None, size=1024, want=None, by=None, cage=None, margin=None, sharp=60):
        """What `high` has, as pictures on this one's uv, (size, size, 3) or (size, size); row 0 is the top, uv v = 1. want, of these:
        normal (green up), color, ao, edge, cavity, thin, proud (each "edge=.004": how far, metres), height (metres out), p, n (where and which way, floats),
        face, mat (numbers of high's triangles, not of this one's; -1 for none), mask. Left out: normal, ao and, if high has c, color. No high: of itself, to paint by your own code.
        by: your own numbers by point of high's, {"warts": (n,) or (n, k)}, or by corner, (m, 3, k), as the uv of cut cloth is: {"cloth": o.uv}: each a picture of floats under its name, carried past the pieces' edges. One that runs round
        and begins again, 0 beside 1, is led on over that seam; to say it yourself: {"along": (x, P)}, P its whole turn (one, or by point).
        Fields are 0..255: edge 255 on an edge, 0 that far beside it; cavity 255 in a hollow; ao 255 in the open, by what stands within 10 cm, of a large thing within a twentieth of it ("ao=1": 1 m). What is wrong is printed, and in told["wrong"].
        With no n of its own it is shaded as write() has it then: sharp where it turns by more than 50 degrees."""
        if high is not None and not isinstance(high, Mesh) or isinstance(size, Mesh):
            raise Wrong(f"bake: high is {type(high).__name__}, and it is one Mesh" + (", with the size after it" if isinstance(size, Mesh) else ""), "low.bake(high, 2048), and of several low.bake(a + b, 2048)")
        of = high if high is not None else self
        want = list(want.replace(",", " ").split() if isinstance(want, str) else want or (["normal"] if high is not None else []) + ["ao"] + (["color"] if of.c is not None else []))
        if high is not None and any(x.split("=")[0] == "normal" for x in want):
            self._soften()
        files = [self._arrays("n", "mat", *(() if high is not None else ("c",)))] + ([high._arrays("n", "mat", "c")] if high is not None else [])
        kept, turns = {}, {}
        for k, x in (by or {}).items():
            if isinstance(x, tuple) and len(x) == 2 and len(np.shape(x[0])) == 1 and np.shape(x[1]) in ((), np.shape(x[0])):
                a, turn = np.asarray(x[0], np.float64), np.asarray(x[1], np.float64)
                if not (turn > 0).all():
                    raise Wrong(f"by: {k} has a turn of {turn.min():g}, and it is how much the number grows once round")
                turns[k] = first = float((a / turn).min()) if len(a) else 0.
                a = (a / turn - first) * 2 * np.pi
                x = np.stack([np.cos(a), np.sin(a), np.broadcast_to(turn, a.shape)], 1)
            kept[k] = np.asarray(x, np.float32)
        if any(x.ndim == 3 for x in kept.values()):
            # By corner: each corner a point of its own, shaded as it was.
            for k, x in kept.items():
                if x.ndim == 3 and x.shape[:2] != of.f.shape:
                    raise Wrong(f"by: {k} is {x.shape}, and by corner it is ({len(of.f)}, 3, k)")
            n = of.n if of.n is not None else of.normals(sharp).n
            kept = {k: x.reshape(-1, x.shape[2]) if x.ndim == 3 else x[of.f.reshape(-1)] if len(x) == len(of.v) else x for k, x in kept.items()}
            of = of.copy(v=of.v[of.f.reshape(-1)], f=np.arange(of.f.size).reshape(-1, 3), n=n, c=None if of.c is None else of.c[of.f.reshape(-1)], uv=of.uv, bones=None, joints=None, weights=None)
            files[-1] = of._arrays("n", "mat", "c")
        for k, x in kept.items():
            if x.ndim not in (1, 2) or len(x) != len(of.v):
                raise Wrong(f"by: {k} is {x.shape}, and it is ({len(of.v)},) or ({len(of.v)}, k), a number or more a point" + (" of high's" if high is not None else ""))
        of, kept, back = _led_over(of, kept, [k for k in kept if k not in turns], sharp)
        if back:
            files[-1] = of._arrays("n", "mat", "c")
        if kept:
            files[-1]["by"] = np.concatenate([x.reshape(len(x), -1) for x in (*kept.values(), *(y for b in back.values() for a in b.values() for y in a))], 1)
        r = _job("bake", files, size=size, want=want, cage=cage, margin=margin, sharp=sharp, mats=of.mats, lows=self.mats)
        o, asked = {}, {}
        for k, x in r["arrays"].items():
            # Under its short name, but where that is another's already: two widths of one.
            short = k.split("=")[0]
            if short != k and short not in o and short not in r["arrays"]:
                asked[k], k = short, short
            o[k] = x[..., 0] if x.ndim == 3 and x.shape[2] == 1 else x
        o = _Maps(o, asked)
        if kept:
            all_, at = r["arrays"]["by"].reshape(size, size, -1), 0
            o.pop("by")
            for k, x in kept.items():
                wide = 1 if x.ndim == 1 else x.shape[1]
                o[k], at = all_[..., at] if x.ndim == 1 else all_[..., at:at + wide], at + wide
                if k in turns:
                    a = np.arctan2(o[k][..., 1], o[k][..., 0]) / (2 * np.pi)
                    o[k] = ((np.where(a < -1e-6, a + 1, np.maximum(a, 0)) + turns[k]) * o[k][..., 2]).astype(np.float32)
            for k, b in back.items():
                for i in b:
                    x = o[k] if o[k].ndim == 2 else o[k][..., i]
                    x -= np.where(x >= all_[..., at], all_[..., at + 1], 0)
                    at += 2
        # How its pieces lie is the mesh's own: said once of these UVs, whatever is baked on them after.
        lies = hash((self.uv.shape, self.uv.tobytes()))
        r["wrong"] = [x for x in r.get("wrong", ()) if not x.startswith(("bake_room", "bake_edge")) or (lies, x[:9]) not in _heard]
        _heard.update((lies, x[:9]) for x in r["wrong"] if x.startswith(("bake_room", "bake_edge")))
        # A file's stuffs one by one against the whole for their shade alone: a fault that many have is said of the first; told has all.
        if high is not None and not by and not {"normal", "color", "height", "p", "n"} & set(want):
            _heard.update(x for x in r["wrong"] if ("shade", x[:9]) in _heard)
            _heard.update([("shade", x[:9]) for x in r["wrong"]])
        if any(x.startswith("bake_empty") for x in r["wrong"]):          # which of many parts it was
            at, size_ = of.v[np.unique(of.f)], lambda x: " x ".join(f"{1e3 * y:.3g}" for y in np.ptp(x, axis=0))
            r["wrong"] = [x.replace(" is empty:", f" is empty in {', '.join(of.mats[i] for i in np.unique(of.mat)[:3])}, {size_(at)} mm at {at.mean(0).round(3).tolist()}:", 1) if x.startswith("bake_empty") else x for x in r["wrong"]]
        # An edge finer than the pixels of a small bake is said once, and where a picture of 2048 would draw it only when it is written as small as that.
        for x in [x for x in r["wrong"] if x.startswith("bake_thin")]:
            name = self.mats[int(self.mat[0])]
            if size < r.get("draws", 0) <= 2048:
                _tries[name, x.split("=")[0]] = size, x
            if size < r.get("draws", 0) <= 2048 or (name, x.split("=")[0]) in _heard:
                _heard.add(x)
            _heard.add((name, x.split("=")[0]))
        if not r["wrong"]:
            del r["wrong"]
        self.told = _Seen(_shown({k: r[k] for k in ("missed", "cage", "pieces", "coverage", "px_per_m", "stretch", "wrong") if k in r}))
        return o

    def dented(self, height, normal=None):
        """The normal picture of `height`, (size, size) metres out of the skin by pixel, on this one's uv: what is too small for triangles. normal: one of bake()'s
        that it goes over."""
        h = np.asarray(height, np.float32)
        if h.ndim != 2 or h.shape[0] != h.shape[1] or h.dtype.kind != "f":
            raise Wrong(f"height is {h.shape}, and it is (size, size), metres")
        size = len(h)
        _fits("dented: height", float(np.ptp(h)) if h.size else 0, self.v)
        if normal is not None and np.shape(normal)[:2] != h.shape:
            raise Wrong(f"height is {h.shape} and normal {np.shape(normal)}: they are to be alike")
        face = self.bake(size=size, want="face")["face"]
        a, b = self.v[self.f[:, 1:]] - self.v[self.f[:, :1]], self.uv[:, 1:] - self.uv[:, :1]
        by = b[:, 0, 0] * b[:, 1, 1] - b[:, 0, 1] * b[:, 1, 0]
        by = np.where(np.abs(by) < 1e-20, 1e-20, by)[:, None]
        # Metres of skin for one of uv, along u and along v.
        u, v = (np.linalg.norm(x, axis=1) for x in ((a[:, 0] * b[:, 1, 1:] - a[:, 1] * b[:, 0, 1:]) / by, (a[:, 1] * b[:, 0, :1] - a[:, 0] * b[:, 1, :1]) / by))
        all_, all_h, steep, out = face >= 0, h, [], np.empty((size, size, 3), np.uint8)
        # Some rows at a time, with those beside them that are looked at.
        for top_ in range(0, size, 512):
            lo, hi = max(top_ - 4, 0), min(top_ + 516, size)
            mine = slice(top_ - lo, min(top_ + 512, size) - lo)
            on, h = all_[lo:hi], all_h[lo:hi]

            # Not over the edge of a piece, whose other side is another place.
            def slope(axis):
                def beside(a, k):
                    o = np.roll(a, -k, axis)
                    if a is on:
                        o[(slice(None),) * axis + (slice(-k, None) if k > 0 else slice(0, -k),)] = False
                    return o
                f, g = beside(on, 1), beside(on, -1)
                to, back = np.where(f, beside(h, 1) - h, 0), np.where(g, h - beside(h, -1), 0)
                o, all_on = (to + back) / np.maximum(f.astype(np.float32) + g, 1), f & g
                # The two beside it alone make a line of a few pixels half as deep as it is: four to each side, and never steeper than what lies next to it can be, so
                # that a step gets no ripples.
                fine = (h.dtype.type(.8)) * (beside(h, 1) - beside(h, -1))
                for k, w in ((2, -1 / 5), (3, 4 / 105), (4, -1 / 280)):
                    fine += h.dtype.type(w) * (beside(h, k) - beside(h, -k))
                    all_on &= beside(on, k) & beside(on, -k)
                top = np.maximum(np.abs(to), np.abs(back)) * np.float32(1.6)
                return np.where(all_on, np.clip(fine, -top, top), o)[mine] * size
            x, y = slope(1), slope(0)
            on, h, at = on[mine], h[mine], face[top_:top_ + 512]
            x, y = -x / np.maximum(u, 1e-12)[at], y / np.maximum(v, 1e-12)[at]
            if normal is not None:
                n = np.asarray(normal)[top_:top_ + 512]
                n = n / np.float32(127.5) - 1 if n.dtype == np.uint8 else n * np.float32(2) - 1
                z = np.maximum(n[..., 2], .05)
                x, y = x + n[..., 0] / z, y + n[..., 1] / z
            else:
                steep.append(np.hypot(x, y)[on].astype(np.float32))
            o = np.stack([np.where(on, x, 0), np.where(on, y, 0), np.ones_like(h)], -1)
            out[top_:top_ + 512] = np.rint((o / np.linalg.norm(o, axis=-1, keepdims=True) * .5 + .5) * 255).astype(np.uint8)
        if normal is None:
            # A step of the picture is .45 degrees: a relief under half of it nearly everywhere is gone, and its maker would not know.
            steep = np.concatenate(steep)
            some = steep[steep > 1e-6]
            if len(some) > .5 * len(steep) and np.median(some) < .0035 and np.percentile(some, 99.5) < .035:
                _say(f"dented: this relief is only {np.degrees(np.median(some)):.2g} degrees steep in its middle, and a normal picture holds nothing under .25: "
                      f"{100 * np.mean(some < .0039):.0f} % of it is lost. Brushed metal is about .5 to 2 degrees: height times {.01 / np.median(some):.1g}")
        return out

    def _several(self, r, mats):
        g, o, a, b = r["arrays"], [], 0, 0
        for nv, nf in g["each"]:
            m = Mesh(g["v"][a:a + nv], g["f"][b:b + nf].astype(np.int64) - a, mat=g["mat"].reshape(-1)[b:b + nf].astype(np.int64) if "mat" in g else mats[0], mats=mats, _sure=True)
            m.uv, m.n = (g[k][b:b + nf] if k in g and getattr(self, k) is not None else None for k in ("uv", "n"))
            o.append(m)
            a, b = a + nv, b + nf
        return o

    def strands(self, kind="fur", mat="Fur", tris=40000, **options):
        """Hair, fur, grass .. on it, alone, with looks: add it. Fur by its numbers, each one for all or an array by point: length= (metres, 0 bare) lie= (n, 3) density=
        under= clump= curl= stiff= wide= lock= wave= fly= root= tip=, its colours in its pictures, as said and never the skin's; where length or density falls to 0 it thins out over edge= metres (by itself 2 lengths, 35 mm at most; 0: cut off), and undercoat() paints the skin there; strands= hairs in all, vary= one lighter than the next (.25). Wool in rings: curl=1, clump=.9; tousled: .4, .7; silky: 0, .45.
        other= the colour of often= (0 to 1) of them, hair by hair: grey. "hair" by the same numbers, or lines=, is for people's hair, 1 to 60 mm: strips of just the
        hairs there are, the skin seen between them. density=1: 200 a cm2, as on a head (a hound 5, a boar .2), finer and shorter where it is less: to 0 over the last cm a soft edge
        at a muzzle, an eye, a scar, a brow. Few, as lashes or stubble (strands=11500, length=.0017): each by itself. real=True: each hair too, which write() puts beside the
        .glb as <name>_Groom.abc for near by, its strips then a node of their own; lines=(k, points, 3), to a million: the hairs themselves. Long hair: locks=(k, points, 3), the middle of each lock from its root on, as you drew it: it is filled
        with hairs that fall into smaller locks and fine ends, and what else is said is by lock (lock= its width). They lie on all of this mesh: join to it what
        hair is to go round. told["wrong"]: what cannot look right, and what mends it; told["stand"]: how far the
        hairs stand off the skin, in the middle of all, and where they lie flattest and stand most. How it shines is rough in its looks: to .55 groomed, .8 dry or dusty.
        Combed hair as you see it, by its shape: sheets=[(k, points, 3), ..], each of lines side by side, root first, and the hair between them one body: a closed one under strips
        that lie on it in layers and are lit as it is, ends in single hairs. The last line on the first: round, as tress() gives. By sheet or for all: ends=1 (0: shut to its end, as
        plaited or tied), lock= metres, how wide its broad waves are, 0 none; fly=1 single hairs; wide= a hair; root= tip= by sheet, or an array by line in each.
        Other kinds, or how=: what comb() takes, arrays by point too."""
        if "sheets" in options:
            return self._combed(kind, "Hair" if mat == "Fur" else mat, tris, **options)
        n = len(self.v)
        numbers = {"length", "lie", "density", "under", "clump", "curl", "stiff", "wide", "lock", "wave", "fly", "root", "tip", "other", "often", "lines", "locks", "strands", "seed", "vary", "real", "edge"}
        # Long hair by a length and what comb() takes is combed; short hair, and what is drawn, is strips of these very hairs.
        own = kind == "hair" and set(options) <= numbers and ("locks" in options or ("length" not in options if "lines" in options else "length" in options and (
            np.max(np.asarray(options["length"], np.float64), initial=0) <= .06 or bool({"lie", "often", "fly", "vary", "strands", "real"} & set(options)))))
        head = own and "locks" not in options
        if kind == "hair" and not own and np.ndim(options.get("lines")) == 3 and len(options["lines"]) > 200:
            raise Wrong(f"{len(options['lines'])} lines are the hairs themselves, and with {', '.join(sorted(set(options) - numbers) or ['length'])} hair is combed by a few", 'strands("hair", lines=, root=, tip=, wide=) alone')
        if (real := options.get("real")) and (kind != "fur" and not own or set(options) - numbers):
            raise Wrong(f"real=True goes with fur and hair by their numbers, and not with {', '.join(sorted(set(options) - numbers)) or kind}", "how= or comb() for the others, as strips")
        if own or kind == "fur" and set(options) <= numbers:
            by = {**({} if "lines" in options or "locks" in options else {"length": .02}), **options}
            by.pop("real", None)
            drawn = next((k for k in ("locks", "lines") if k in by), None)
            if drawn:
                by[drawn] = np.asarray(by[drawn], np.float32)
                n = len(by[drawn])
            long, body = (float(np.max(x, initial=0)) for x in (by.get("length", 0), np.linalg.norm(np.ptp(self.v, axis=0))))
            if long > max(1, body):
                raise Wrong(f"length is in metres, and {long:g} is longer than all it grows on, {body:.3g} from end to end", "2 cm are length=.02")
            if ("other" in by or "often" in by) and (drawn or "other" not in by):
                raise Wrong("often= is how many of the hairs have the colour other=, where hair grows by numbers", "root= and tip= by line" if drawn else "other=(170, 165, 160)")
            job = {k: by.pop(k) for k in ("strands", "seed", "vary", "edge") if k in by}
            for k, x in by.items():
                if k == drawn:
                    continue
                x = _hue(k, x) if k in ("root", "tip", "other") else np.asarray(x)
                if x.ndim and len(x) != n and not (k in ("lie", "root", "tip", "other") and x.shape == (3,)):
                    raise Wrong(f"{k} is {x.shape}: one for all, or one for each of the {n} {drawn or 'points'}")
                by[k] = x if len(np.atleast_1d(x)) == n and x.ndim else np.tile(x, (n, 1) if x.ndim else n)
            skin = {"v": self.v, "f": self.f.astype(np.uint32), **({} if "locks" in by else self._painted_on())}
            r = _job("coat", [skin, by] if drawn else [{**skin, **by}], mat=mat, tris=tris, real=bool(real), **({"head": True} if head else {}), **job)
            o, ends = self._worn(r, mat, real), {k: r["arrays"][k].reshape(-1) for k in ("edge_in", "edge_over", "edge_like") if k in r["arrays"]}
            if not drawn and long < .0025 and len(o.v):
                # Few strips are broad ones, and a broad one lies no lower than it bends.
                q = o.v[np.linspace(0, len(o.v) - 1, min(len(o.v), 3000)).astype(np.int64)]
                high = float(np.percentile(ask("rays", path=npz(o=np.float32(q)), on=[self.copy(uv=None, n=None, c=None)])["arrays"]["t"], 90))
                if high > max(2.2 * long, long + .001):
                    o.told = _shown({**getattr(o, "told", {}), "wrong": [*getattr(o, "told", {}).get("wrong", ()), f"strands: hair of {long * 1e3:.2g} mm comes out {high * 1e3:.2g} mm high: {tris} triangles are strips broader than it is long. "
                                                                        f"Fix: tris={int(np.ceil(tris * min((high / (long + .0007)) ** 2, 20) / 1000)) * 1000}, or paint it, as a picture"]})
            if ends:
                o.grew = {"v": skin["v"], "f": skin["f"], **by, **ends}
            return o
        by = {k: v for k, v in options.items() if isinstance(v, np.ndarray) and len(v) == n and v.ndim < 3}
        rest = {k: v for k, v in options.items() if k not in by}
        o = self.comb(kind, mat=mat, tris=tris, **({"skin": npz(v=self.v, f=self.f, **by)} if by else {}), **rest)
        for look in o.looks.values():
            if np.ndim(look.get("normal")) == 3 and not _leans(look["normal"]):
                del look["normal"]
        return o if self.bones is None and not self.shapes else o.hung(self, _strips=True)

    def undercoat(self, *coats, past=None):
        """A copy whose pictures have what of these coats, each as strands() gave it, lies on the skin itself: their colour, and down too small for strips that thins out `past` metres (by itself, 4 to
        9 mm) over the bare skin; the skin's own relief stays. So nothing shows where strips begin: skin = skin.undercoat(fur, mane). For fur and hair by length=."""
        for c in coats:
            if not isinstance(c, Mesh) or "grew" not in c.__dict__:
                raise Wrong("undercoat() takes what strands() gave of fur or hair by length=, before it is joined to anything", "fur = m.strands(..); m = m.undercoat(fur); (m + fur).write(..)")
        if self.uv is None or not self.looks:
            raise Wrong("undercoat() paints on pictures, and this has no " + ("uv" if self.uv is None else "looks"), "m = m.unwrap(2048); m.looks = {..}; m = m.undercoat(fur)")
        o = self.copy()
        o.looks = dict(self.looks)
        for i, name in enumerate(self.mats):
            look, on = dict(self.looks.get(name, {})), np.asarray(self.mat) == i
            if not on.any() or "glass" in look:
                continue
            part = Mesh(self.v, self.f[on], uv=self.uv[on], n=None if self.n is None else self.n[on], mat=name, _sure=True)
            size = max([len(x) for x in look.values() if isinstance(x, np.ndarray) and x.ndim >= 2] or [2048])
            at = part.bake(size=size, want="p n face")
            is_ = at["face"] >= 0
            q = np.flatnonzero(is_ & _about(at["p"], coats, .01 if past is None else float(past)))               # the pixels that hair is anywhere near
            p, n = at["p"].reshape(-1, 3)[q], at["n"].reshape(-1, 3)[q]
            del at
            side = part.v[part.f[:, 1:]] - part.v[part.f[:, :1]]
            flat = part.uv[:, 1:] - part.uv[:, :1]
            px = float(np.sqrt(np.linalg.norm(np.cross(side[:, 0], side[:, 1]), axis=1).sum() / max(np.abs(flat[:, 0, 0] * flat[:, 1, 1] - flat[:, 0, 1] * flat[:, 1, 0]).sum(), 1e-12)) / size)
            much, high, hue = np.zeros(len(p), np.float32), np.zeros(len(p), np.float32), np.zeros((len(p), 3), np.float32)
            for c in coats if len(p) else ():
                r = _job("under", [c.grew, {"at": p, "out": n}], px=px, **({} if past is None else {"past": float(past)}))["arrays"]
                a = r["much"].reshape(-1)
                hue += (r["hue"].reshape(-1, 3) - hue) * a[:, None]
                high, much = high * (1 - a) + r["high"].reshape(-1), much + a - much * a
            del p, n
            some = np.flatnonzero(much)
            if not len(some):
                continue
            q, much, high, hue = q[some], much[some], high[some], hue[some]

            def picture(key, usual, deep):
                x = look.get(key, usual)
                x = _hue(key, x) if key == "color" else np.asarray(x)
                x = x if x.dtype == np.uint8 else np.rint(np.clip(x, 0, 1) * 255).astype(np.uint8)
                if x.ndim >= 2 and len(x) != size:
                    x = np.repeat(np.repeat(x, size // len(x), 0), size // len(x), 1)
                return np.array(np.broadcast_to(x, (size, size) + ((x.shape[-1],) if deep else ())))
            # What is light and dark in the skin near by stays so under hair: its folds and pores, or the band is paint.
            color = picture("color", "#808080", True)
            lit = (color[..., :3].sum(-1, np.uint16) / np.float32(3) + 4) * is_
            there, mean = is_.astype(np.float32), lit
            for axis in (0, 1):
                for _ in range(2):
                    there, mean = (_mean_round(x, max(size // 128, 2), axis) for x in (there, mean))
            hue *= np.clip(lit.reshape(-1)[q] * there.reshape(-1)[q] / np.maximum(mean.reshape(-1)[q], 1e-3), .5, 1.5)[:, None] ** np.float32(.8)
            del lit, there, mean
            deep = color.shape[-1]
            x = color.reshape(-1, deep)[q]
            x[:, :3] = np.rint(np.clip(x[:, :3] + (hue - x[:, :3]) * much[:, None], 0, 255))
            color.reshape(-1, deep)[q] = x
            del hue
            rough = picture("rough", .6, False)
            x = rough.reshape(-1)[q]
            rough.reshape(-1)[q] = np.rint(x + (np.float32(184) - x) * much)
            relief = np.zeros(size * size, np.float32)
            relief[q] = high
            down = part.dented(relief.reshape(size, size)).reshape(-1, 3)[q]
            del relief
            normal = picture("normal", np.array([128, 128, 255], np.uint8), True)
            deep = normal.shape[-1]
            whole = normal.reshape(-1, deep)[q]
            x = (whole[:, :3] / np.float32(127.5) - 1) + (down / np.float32(127.5) - 1) * np.float32([1, 1, 0])  # down lies on the skin's own relief
            whole[:, :3] = np.rint((x / np.maximum(np.linalg.norm(x, axis=1, keepdims=True), 1e-6) * .5 + .5) * 255)
            normal.reshape(-1, deep)[q] = whole
            look.update(color=color, rough=rough, **_leans(normal))
            o.looks[name] = look
        return o

    def _combed(self, kind, mat, tris, sheets, root="#33261a", tip=None, ends=1, lock=-1, fly=1, wide=8e-5, real=False, **options):
        if kind not in ("fur", "hair") or set(options) - {"strands", "seed", "vary"}:
            raise Wrong(f"sheets= takes ends, lock, fly, wide, root, tip, strands, vary, seed and real, and not {', '.join(sorted(set(options) - {'strands', 'seed', 'vary'})) or 'the kind ' + repr(kind)}",
                        "clump, curl and wave are in the lines you draw")
        sheets = [np.asarray(s, np.float32) for s in ([sheets] if np.ndim(sheets[0]) == 2 else sheets)]
        for i, s in enumerate(sheets):
            if s.ndim != 3 or s.shape[2] != 3 or min(s.shape[:2]) < 2:
                raise Wrong(f"sheets[{i}] is {s.shape}, and a sheet is (lines, points of each, 3), 2 lines or more side by side", "of one line with a width: ra.tress(line, wide=.02)")

        def shade(c):
            c = _hue("root= or tip=", c)
            c = c / 255. if c.dtype.kind in "ui" else np.asarray(c, np.float64)
            return np.where(c <= .04045, c / 12.92, ((np.maximum(c, 0) + .055) / 1.055) ** 2.4)

        def hues(name, c):
            by = [c] * len(sheets) if isinstance(c, str) or len(c) == 3 and all(isinstance(x, (int, float, np.number)) for x in c) else list(c)
            if len(by) != len(sheets):
                raise Wrong(f"{name} has {len(by)} colours for {len(sheets)} sheets: one for all, or a list with one a sheet, or with (lines, 3) a sheet")
            by = [shade(x) for x in by]
            for i, (x, s) in enumerate(zip(by, sheets)):
                if x.shape not in ((3,), (len(s), 3)):
                    raise Wrong(f"{name}[{i}] is {x.shape}: a colour, or ({len(s)}, 3), one for each of its lines")
            return np.concatenate([np.broadcast_to(x, (len(s), 3)) for x, s in zip(by, sheets)]).astype(np.float32)

        def each(name, x):
            if np.ndim(x) and len(x) != len(sheets):
                raise Wrong(f"{name} has {len(x)} numbers for {len(sheets)} sheets: one for all, or one a sheet")
            return np.broadcast_to(np.asarray(x, np.float32), len(sheets)).copy()
        a = {"at": np.concatenate([s.reshape(-1, 3) for s in sheets]), "each": np.array([s.shape[:2] for s in sheets], np.uint32), "root": hues("root", root), "tip": hues("tip", root if tip is None else tip),
             "ends": each("ends", ends), "lock": each("lock", lock), "fly": each("fly", fly), "wide": each("wide", wide)}
        return self._worn(_job("swaths", [{"v": self.v, "f": self.f.astype(np.uint32)}, a], mat=mat, tris=tris, real=bool(real), **options), mat, real)

    def _worn(self, r, mat, real):
        """What a job made of hair as a mesh with its looks, on the bones of this."""
        g = r["arrays"]
        o = Mesh(g["v"], g["f"].astype(np.int64), uv=g["uv"], n=g["n"], mat=mat, _sure=True)
        o.looks = {mat: {"color": g["color"], **_leans(g["normal"]), "rough": g["orm"][..., 1], "ao": g["orm"][..., 0], "cut": .36, "two_sided": True, "strips": g["color"].shape[1]}}
        o = o if self.bones is None and not self.shapes else o.hung(self, _strips=True)
        if real:
            o.hairs = [{**{k: x for k, x in g.items() if k.startswith("hair_")}, "said": r["hair"]}]
        o.told = _shown({k: r[k] for k in ("strands", "stand", "wrong") if k in r})
        return o

    def painted(self, mats, size=1024, high=None, **options):
        """A copy with looks, painted by what the program knows of stuffs: {"Oak": ra.tex.like("oak", wear=.4)}, or your own layers of ra.tex; the form of `high` in
        its pictures. Laid out anew unless uv="keep" .. as texture() of a recipe takes. All else of it stays, its uv are new; its stuffs share one picture, which has their colours in it, not c."""
        used = [n for i, n in enumerate(self.right().mats) if (self.mat == i).any()]
        line = []
        for n in used:
            line += ["a.add(", self if len(used) == 1 else self._only(self.mat == self.mats.index(n)), f", {json.dumps(n)})", "\n"]
        line[-1] = ".texture("
        line += [*_words(mats), f", size={int(size)}"]
        if high is not None:
            options = {"high": [(high if len(used) == 1 or n not in high.mats else high._only(high.mat == high.mats.index(n)), n) for n in used if len(used) == 1 or n in high.mats or not set(used) & set(high.mats)], **options}
        for k, v in options.items():
            line += [f", {k}=", *_words(v)]
        g = _make([*line, ").done(full=True, collide=\"none\", ao=0)"], None, False, True)
        look = next(iter(g.looks.values()))
        # Its triangles come back in another order: by where their corners lie each is found again.
        _, to = np.unique(np.concatenate([self.v.astype(np.float32), g.v]) + 0., axis=0, return_inverse=True)
        to = to.reshape(-1)
        a, b = to[self.f], to[len(self.v):][g.f]
        ka, kb = np.argsort(a, 1, kind="stable"), np.argsort(b, 1, kind="stable")
        a, b = np.take_along_axis(a, ka, 1), np.take_along_axis(b, kb, 1)
        ia, ib = np.lexsort(a.T), np.lexsort(b.T)
        if a.shape == b.shape and (a[ia] == b[ib]).all():
            spot = np.empty_like(ka)
            np.put_along_axis(spot, ka, np.arange(3)[None].repeat(len(ka), 0), 1)            # of each corner its rank among the three
            back = np.empty(len(ia), np.int64)
            back[ia] = ib
            k = np.take_along_axis(kb[back], spot, 1)
            o = self.copy(c=None, looks={n: dict(look) for n in used}, **{n: np.take_along_axis(x[back], k[..., None], 1) for n in ("uv", "n") if (x := getattr(g, n)) is not None})
            o.told = g.told
            return o
        h = _job("hung", [self._arrays(), {"v": g.v.astype(np.float32), "f": g.f.astype(np.uint32)}], whole=False, strips=False)["arrays"]
        g.mats, g.looks = used[:1], {used[0]: look}
        g.whence = np.asarray(self.f)[h["tri"].reshape(-1)].astype(np.int64), h["share"].reshape(-1, 3)
        return g._has(self, *g.whence)

    def far(self, tris=(.5, .2, .05), sharp=50):
        """Sparser versions for far away, on the same uv: a list, by share or number of triangles. A closed skin stays closed; of fur and leaves whole ones go and the
        rest are wider. Bones, shapes and colours come along, and by carried() of each what else you have by point."""
        return self._far(tris, sharp, self.looks)

    def _far(self, tris, sharp, looks):
        # What mirrors, glass or as smooth as a wet eye, has to stay round.
        wet = [i for i, n in enumerate(self.mats) if (x := looks.get(n)) and np.ndim(x.get("glass", 0)) + np.ndim(x.get("rough", 1)) == 0 and (x.get("glass") or x.get("rough", 1) <= .1)]
        few = np.atleast_1d(_numbers("far", "tris", tris))
        if few.ndim != 1 or not len(few) or not (few > 0).all() or ((few > 1) & (few < 4)).any():
            raise Wrong(f"far={_short(str(_plain(few)))}: each is a share of its triangles, up to 1, or how many", "far=(.5, .2, .05)")
        if (few > 1).all() and few[0] <= 100 and len(self.f) > 100 * few[0]:
            _shown({"wrong": [f"far={_plain(few)} is so many triangles, of {len(self.f)}. Fix: {_plain(few / 100)} for per cent"]})
        r = _job("far", [self._arrays("n", "mat")], tris=[float(x) for x in np.atleast_1d(tris)], mats=self.mats, sharp=sharp, wet=wet)
        o, at, told = self._several(r, self.mats), 0, _shown({k: r[k] for k in ("wrong",) if k in r})
        for m in o:
            # Each point has what the place of this one has that it is on: colours, bones, and by carried() whatever else.
            i, at = slice(at, at + len(m.v)), at + len(m.v)
            m.whence = corners, share = np.asarray(self.f)[r["arrays"]["pfrom"].reshape(-1)[i]].astype(np.int64), r["arrays"]["pshare"].reshape(-1, 3)[i]
            m.looks, m.told = dict(self.looks), dict(told)
            m._has(self, corners, share)
            if self.c is not None:
                m.c = np.rint((self._shades()[corners] * share[..., None]).sum(1)).astype(np.uint8)
        return o

    def collide(self, how="mesh", pieces=8):
        """What an engine collides with, a list of convex meshes: "mesh" its own shape, openings open; "convex" at most so many pieces; "hull" "box" "ball" "capsule"."""
        return self._several(_job("collide", [self._arrays()], how=how, pieces=pieces), ["Collision"])

    def rig(self, at=None, bones=None, hard=None, drop=None, root=None, only=None):
        """A copy with bones, joints and weights: found from its shape, or where at={"knee_l": (x, y, z), "arm": [(..), (..), (..)]} says. spec("bones"). m.rig(f): f the flesh() it is the skin of, its own bones."""
        if isinstance(at, flesh):
            return at.hung(self)
        if isinstance(at, dict) and len(self.v):
            lo, hi = self.bounds()
            size, off = float(np.linalg.norm(np.subtract(hi, lo))), []
            for k, x in at.items():
                try:
                    x = np.asarray(x, np.float64)
                except (TypeError, ValueError):
                    continue
                if x.ndim in (1, 2) and x.shape[-1] == 3 and x.size:
                    off.append((float(np.linalg.norm(np.maximum(np.maximum(lo - x, x - hi), 0), axis=-1).max()), str(k)))
            if off and max(off)[0] > .5 * size:
                _shown({"wrong": [f"rig: {max(off)[1]} is given {max(off)[0]:.3g} m outside of the mesh, which is {size:.3g} m from end to end, from {np.round(lo, 3).tolist()} to {np.round(hi, 3).tolist()}. Fix: places in the mesh's own metres; centimetres are / 100"]})
        r = _job("bones", [self._arrays("mat")], at=_plain(at), bones=_plain(bones), hard=hard, drop=drop, base=_plain(root), only=only, mats=self.mats)
        g = r["arrays"]
        o = self.copy(bones=Bones(r["names"], g["up"], g["at"], g["turn"]), joints=g["j"].astype(np.int64), weights=g["w"])
        o.told["notes"] = r.get("notes", [])
        if self.clips and (self.bones is None or self.bones.names != o.bones.names):
            o.clips, o.lent = {}, {}
            o._tell(f"rig: {', '.join(self.clips)} moved the bones it had, and {'goes' if len(self.clips) == 1 else 'go'} with those. Fix: clips for the new bones, or keep the old ones")
        return o

    def posed(self, turns, time=0):
        """A copy with bones turned from how they stand: {"arm_01_l": (x, y, z) degrees about its own axes}; or as a clip has them after so many seconds: "Walk", 1.2."""
        b = self.bones
        if b is None:
            raise Wrong("posed: it has no bones", "m.rig() first, or .hold(bones)")
        if isinstance(turns, str):
            c, m = _at_time(self._clip(turns), time), self
            if much := {n: float(x[0]) for n, x in c.get("shapes", {}).items() if n in self.shapes and x[0]}:
                m = self.shaped(**much)
            return m.copy(v=_bent(m, _stances(b, c, [0])[0]), n=None, t=None)
        if not isinstance(turns, dict):
            raise Wrong(f"posed: {type(turns).__name__} says no turns", 'posed({"arm_01_l": (0, 60, 0)}), or the name of a clip and a time: posed("Walk", 1.2)')
        t = np.zeros((1, len(b), 3), np.float32)
        for n, x in turns.items():
            if n not in b.names:
                raise Wrong(f"there is no bone {n}; there are {', '.join(b.names)}")
            try:
                good = np.shape(x) == (3,) and np.isfinite(_f64(x)).all()
            except (TypeError, ValueError):
                good = False
            if not good:
                raise Wrong(f"posed: {n} is {_short(repr(x))}, and a turn is three numbers, degrees about its own x, y and z", f'{{"{n}": (0, {x:g}, 0)}}' if isinstance(x, (int, float)) and x == x else None)
            t[0, b.names.index(n)] = x
        return self.copy(v=_bent(self, _stances(b, {"turn": t}, [0])[0]), n=None, t=None)

    def shaped(self, **much):
        """A copy with its shapes so far on: m.shaped(blink=1, jaw=.4), to look at; posed() after it."""
        v = _f64(self.v)
        for n, x in much.items():
            if n not in self.shapes:
                raise Wrong(f"there is no shape {n}" + (f"; there are {', '.join(self.shapes)}" if self.shapes else ": m.shapes has none"))
            half, whole = _two(self.shapes[n], n, len(self.v))
            v = v + whole * x + (half - whole / 2) * (4 * x * (1 - x))
        return self.copy(v=v.astype(np.float32), n=None, t=None)

    def pulled(self, *pulls, hold=.03, folds=0, deep=1, wide=None, seed=1):
        """How far each point goes, (2, n, 3), when the skin is drawn at some lines and all round them comes along, as over the bone of a face: m.shapes["snarl"] = m.pulled(..), or m.shaped(snarl=1) for a still.
        A pull: (line on the skin (k, 3), how far it goes, (3,) metres or one a point; 0, 0, 0 holds it there), or (opening, opening.to(m, ..)), its edges as they go there. wide: how near to a line a point takes that itself, metres.
        hold: metres, how far off a pull is still felt, or by point: .008 where skin is tight on bone, a muzzle's back, a temple; .05 on a cheek. It goes over the skin: what the lower lip does the upper does not feel.
        folds: metres from one to the next, or by point, 0 none: where the skin is pushed together it gathers into folds across the push, as high as the skin left over needs, times deep (by point too). They need a mesh of a quarter of that."""
        v, n = _f64(self.v), len(self.v)
        by = lambda x, what: np.broadcast_to(_numbers("pulled", what, x), (n,)).astype(np.float64)          # noqa: E731
        hold, folds, deep = by(hold, "hold"), by(folds, "folds"), by(deep, "deep")
        if not (hold > 0).all() or (folds < 0).any():
            raise Wrong("pulled: hold is over 0 and folds 0 or more, metres")
        _, one, to = np.unique(self.v, axis=0, return_index=True, return_inverse=True)        # one point where corners meet
        to = to.reshape(-1)
        f = to[self.f]
        f = f[(f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 2] != f[:, 0])]
        x, k = v[one], len(one)
        long = float(np.median(np.linalg.norm(x[f[:, 0]] - x[f[:, 1]], axis=1)))
        least = max(.004, 1.5 * long) if wide is None else float(wide)
        by_hand = wide is not None
        # ---- what is given: where, and how far
        given, much, near, balls_ = np.zeros((k, 6)), np.zeros(k), np.full(k, np.inf), []
        for i, pull in enumerate(pulls):
            if not isinstance(pull, (tuple, list)) or len(pull) != 2:
                raise Wrong(f"pulled: pull {i} is no pair", "(line, (0, .002, .006)), or (opening, opening.to(m, 1))")
            line, way = pull
            if isinstance(line, opening):
                way = np.concatenate([y[one] for y in _two(way, f"of pull {i}", n)], 1)
                d, wide = np.abs(line.near(np.float32(x))[0]), least
                balls_ += [(line.ball[0] * [k_, 1, 1], line.ball[1]) for k_ in ((1, -1) if line.mirror else (1,))] if line.ball else []
            else:
                line = _numbers("pulled", f"line {i}", line)
                way = _numbers("pulled", f"how far line {i} goes", way)
                if line.ndim != 2 or line.shape[1] != 3 or way.shape not in ((3,), line.shape):
                    raise Wrong(f"pulled: pull {i} is a line {line.shape} and goes {way.shape}: (k, 3), and (3,) or one for each of its points")
                _fits(f"pulled: how far line {i} goes", np.linalg.norm(way, axis=-1), v)
                if way.ndim == 1:
                    way = np.tile(way, (len(line), 1))
                fine = curve(line, long, way) if len(line) > 1 else (line, way)
                d, _, at, _ = strokes(np.float32(x), [np.float32(fine[0])], where=True)
                wide = least if by_hand else max(least, .8 * float(np.linalg.norm(way, axis=1).max()))      # drawn far by a hair's breadth, skin would only fold up there
                if not d.min() < 3 * wide:
                    raise Wrong(f"pulled: line {i} lies {d.min() * 1e3:.2g} mm off the skin at the nearest", "a line on it, as c.stroke() takes one")
                way = np.stack([np.interp(at, np.arange(len(fine[0])), fine[1][:, j]) for j in range(3)], 1) @ np.hstack([np.eye(3) / 2, np.eye(3)])
            w = np.clip(1.5 - d / wide, 0, 1)
            given, much, near = given + way * w[:, None], much + w, np.minimum(near, d / wide)
        given /= np.maximum(much, 1e-30)[:, None]
        if not (much > 0).any():
            return np.zeros((2, n, 3), np.float32)
        # ---- the rest: an elastic skin that is held to what lies under it
        e, w, area = _springs(x, f)
        own = area / hold[one] ** 2 + np.minimum(much, 1) ** 3 * 1e3 * np.bincount(e.reshape(-1), np.repeat(w, 2), k)
        u = _eased(e, w, own, (own - area / hold[one] ** 2)[:, None] * given, given * np.minimum(much, 1)[:, None])
        ways = _ways_at(x, f)
        # On bone it slides, and does not go in.
        free = np.clip(near - 1.5, 0, 1)[:, None]
        half, u = (y - ways * (np.minimum((y * ways).sum(1, keepdims=True), 0) * free) for y in (u[:, :3], u[:, 3:]))
        if folds.max() > 0:
            less, phase = _gathered(x, f, e, w, u, long)
            size = folds[one]
            on = size > 0
            size = np.where(on, size, 1)
            # What is left over of the skin goes up and down: a wave of that length has so much more way in it.
            # The first tenth of it skin takes without a fold; and no fold is as high all along.
            wave = float(np.median(size[on]))
            some = .75 + .6 * noise(np.float32(x), wave * 4, octaves=2, seed=seed + 7)
            high = size * np.sqrt(np.maximum(less - .1, 0)) / np.pi * deep[one] * on * np.clip(near, 0, 1) * np.clip(some, 0, 1.3)
            t = phase / size + .5 * noise(np.float32(x), wave * 4, octaves=2, seed=seed)
            i, j = e.T
            seen = (high[i] > .02 * size[i]) & (np.linalg.norm(x[i] - x[j], axis=1) > 0)
            if seen.sum() > 200:
                wide_ = float(np.median(np.linalg.norm(x[i] - x[j], axis=1)[seen] / size[i][seen]))
                if wide_ > .4:
                    _say(f"pulled: folds of {wave * 1e3:.2g} mm on triangles of {wide_ * wave * 1e3:.2g} mm come out as notches. Fix: folds={2.5 * wide_ * wave:.2g} .., or fewer(keep=) with more of them there")
            ridge = 2 * np.sqrt(np.sin(np.pi * t) ** 2 + .01) - .7          # round above, narrow below
            u = u + ways * (high * ridge)[:, None]
            half = half + ways * (high * ridge * .5 ** .5)[:, None]
        for c, ball in balls_:         # and over an eyeball it stays over it
            was = np.linalg.norm(x - c, axis=1)
            for y in (half, u):
                to_ = x + y - c
                r = np.linalg.norm(to_, axis=1)
                y += to_ * (np.where(was > ball, np.maximum(np.minimum(was, ball * 1.08) / np.maximum(r, 1e-12), 1), 1) - 1)[:, None]
        before, after = (np.cross(y[f[:, 1]] - y[f[:, 0]], y[f[:, 2]] - y[f[:, 0]]) for y in (x, x + u))
        over = np.nonzero(((before * after).sum(1) < -.5 * np.linalg.norm(before, axis=1) * np.linalg.norm(after, axis=1)) & (np.linalg.norm(before, axis=1) > .1 * long * long))[0]
        if len(over) and np.linalg.norm(before[over], axis=1).sum() > .001 * np.linalg.norm(before, axis=1).sum():
            at = np.median(x[f[over]].mean(1), 0)
            i = over[np.argmin(((x[f[over]].mean(1) - at) ** 2).sum(1))]
            _say(f"pulled: {len(over)} triangles are turned over, as about ({", ".join(f"{y:.3g}" for y in x[f[i]].mean(0))}): two pulls there go against each other over too short a way. Fix: less of one, or its line farther off")
        return np.float32([half[to], u[to]])

    def stand(self, name):
        """A copy that stands with that shape on, and the shape leads back: what is grown on it then covers the lid when it is shut too.
        fur = m.stand("blink").strands("fur", ..).stand("blink")"""
        o = self.shaped(**{name: 1})
        half, whole = _two(self.shapes[name], name, len(self.v))
        o.shapes[name] = np.stack([half - whole, -whole])
        return o

    def _clip(self, name):
        if name not in self.clips:
            raise Wrong(f"there is no clip {name}; " + (f"there are {', '.join(self.clips)}" if self.clips else "this one has none: m.clips has those of a file that was read"))
        return self.clips[name]

    def under(self, *worn, clips=None, every=.25, near=.08):
        """This body, or a garment with bones, without what is never seen of it under what it wears, meshes hung() on it: at rest and in every pose of its clips (clips=["Walk"]: these;
        a list may have clips of your own as write() takes them), one each `every` seconds. told["wrong"]: where it comes through what lies over it (within near metres), and in which
        moment; a plate that bends; cloth drawn out at a joint. What it leaves out is .hidden, by triangle of this one, and write(hides=) hands it on to a game."""
        if self.bones is None:
            raise Wrong("under: it has no bones", "body.rig() first, or a body that was read with its own")
        for k, m in enumerate(worn):
            if not isinstance(m, Mesh) or m.bones is None:
                raise Wrong(f"under: piece {k + 1} of what it wears hangs on no bones", "piece.hung(body, whole=False) for cloth, piece.hung(body, \"spine_05\") for a plate")
            if m.bones.names != self.bones.names:
                raise Wrong(f"under: piece {k + 1} hangs on other bones, or on the same in another order", "piece.hung(body)")
        if not worn:
            raise Wrong("under: what does it wear?", "body.under(coat, plate)")
        # What swings hides nothing for good, and where it is in a pose only the game knows.
        still = [m if m.sway is None else m._only(~(m.loose[m.f] > 0).any(1)) for m in worn]
        worn = [m for m in still if m is not None]
        if not worn:
            raise Wrong("under: all that it wears swings, and may show at any moment what is under it", "body.under(what lies still), and write(hides=) as before")
        some = {n: self._clip(n) for n in clips} if isinstance(clips, (list, tuple)) else dict(self.clips if clips is None else clips)
        at, by = [("rest", 0)], []
        for n, c in some.items():
            fps, many = c.get("fps", 30), len(c["turn"] if c.get("turn") is not None else c["move"])
            on = np.arange(0, many, max(int(round(every * fps)), 1))
            at += [(n, float(i / fps)) for i in on]
            by.append(_stances(self.bones, c, on))
        by = np.concatenate(by) if by else np.zeros((0, len(self.bones), 3, 4), np.float32)
        def held(m):
            return {**m._arrays(), "j": np.asarray(m.joints, np.uint32), "w": np.asarray(m.weights, np.float32)}
        first, all_ = np.cumsum([0] + [len(m.v) for m in worn]), {}
        for k in ("v", "f", "j", "w"):
            all_[k] = np.concatenate([held(m)[k] + (first[i] if k == "f" else 0) for i, m in enumerate(worn)]).astype(np.float32 if k in "vw" else np.uint32)
        one = held(self)
        if len(by):
            one["poses"] = by.reshape(-1, 3, 4)
        g = _job("worn", [one, all_], bones=len(self.bones), near=near)["arrays"]
        seen, deep, when, of = (g[k].reshape(-1) for k in ("seen", "deep", "when", "by"))
        gone = _well_within(self, (seen[self.f] < .04).all(1), (deep > .001) & (seen < .04))      # one way out of 32 is a gap between two triangles, or a glint down the collar
        o = self.copy(f=self.f[~gone], mat=self.mat[~gone], **{k: getattr(self, k)[~gone] for k in ("uv", "n") if getattr(self, k) is not None})
        o.hidden, o.of = gone, self
        names, says = [m.mats[i] for m in worn for i in m.mat], []
        # What is left out comes through nothing.
        left = np.zeros(len(self.v), bool)
        left[o.f] = True
        bad = left & (deep > .001)
        # At rest no more is looked at behind a point than 12 mm, or the other side of a sleeve would count: what is wholly within is told by its own points.
        for m in worn:
            p = m.v[np.unique(m.f)]
            a = ask("rays", path=npz(o=np.float32(p)), on=[self], far=float(np.linalg.norm(np.ptp(self.v, axis=0))))["arrays"]
            far = np.where(a["body"].reshape(-1) >= 0, -np.einsum("ij,ij->i", p - a["p"], a["n"]), 0)
            if (far > .012).mean() > .25:
                says.append(f"{', '.join(m.mats[i] for i in np.unique(m.mat))} lies within the body, {100 * (far > .002).mean():.0f} % of its points and up to {far.max() * 1e3:.0f} mm deep, near "
                            f"{tuple(round(float(x), 3) for x in p[far.argmax()])}, at rest. Fix: wider there, until all of it begins outside")
        for n in dict.fromkeys(names[i] for i in of[bad]):
            p = np.flatnonzero(bad)[[names[i] == n for i in of[bad]]]
            w = p[deep[p].argmax()]
            clip, t = at[when[w]]
            says.append(f"{', '.join(dict.fromkeys(self.mats[i] for i in self.mat[np.isin(self.f, p).any(1)]))} comes through {n} by {'12 mm and more' if not when[w] and deep[w] > .0115 else f'up to {deep[w] * 1e3:.2g} mm'} in {clip} at {t:.2f} s, "
                        f"near {tuple(round(float(x), 3) for x in self.v[w])}, {len(p)} points in all. Fix: more room there, or that edge farther over what it hides")
        for m in worn:
            says += _strained(m, by, at, self)
        o.told = _shown({"wrong": says})
        return o

    def write(self, path, mats=None, far=None, collide=None, sockets=None, clips=None, shapes=None, sharp=50, jpeg=None, hides=None):
        """A .glb, its points as they are. mats: {"Oak": {"color": picture or "#8a6b4f", "normal", "rough", "metal", "ao", "glow": pictures or numbers, and what
        material() takes: glass=1, sheer=.5, cut=.4, two_sided=True ..}}. far: meshes, or as far() takes; <name>_LOD1.glb .. beside it, without pictures: the first's serve all. jpeg=92: colour and roughness/metal as JPEG, half the
        file or less; normals and cut-outs stay PNG. collide: a word of
        collide(), or meshes. sockets: {"grip": (x, y, z)}. Left out: .hulls and .sockets, as read() gives them. With bones: clips {"Wave": {"turn": (frames, bones, 3) degrees or 4, "move": (.., 3), "fps": 30,
        "loop": True, "shapes": {"blink": (frames,)}}}, from how the bones stand, else m.clips; shapes {"smile": (n, 3)}, how far each point goes, else m.shapes; one of (2, n, 3), as an opening's to()
        gives, is written as two, blink and blink_mid: when blink is at x that is at 4 x (1 - x), in clips by itself. The files written, a list.
        hides=body.under(..): what of that body this outfit hides, as <name>_Hides.png in the body's uv, black is hidden: ue_model {art, on: "the body"} takes it, and MetaHuman's Hidden Face Map.
        Into Unreal with Relay's ue_model {art}: far, eyes, fur and "loop" come along. Its own import leaves the _LOD files out and turns and mirrors what hangs on a socket."""
        path = os.fspath(path)
        if not path.endswith(".glb"):
            raise Wrong(f"{path} is to end with .glb")
        _raggedly()
        stem = path[:-4]
        if self.sways and not stem.startswith(_FOLDER + "/"):
            alone, mats, far = _own_stuffs(self, mats, far)
            if alone is not self:
                done = alone.write(path, mats, far, collide, sockets, clips, shapes, sharp, jpeg, hides)
                self.told = alone.told
                return done
        shapes, clips = _keyed(self.shapes if shapes is None else shapes, self._own_clips() if clips is None else clips, len(self.v))
        if not stem.startswith(_FOLDER + "/"):
            for x in [_shape_odd(k, x, self.v) for k, x in shapes.items() if not k.endswith("_mid")] + [_clip_odd(k, x if isinstance(x, dict) else {"turn": x}, self.bones) for k, x in clips.items() if self.bones is not None]:
                if x:
                    self.told = _Seen({**self.told, "wrong": [*self.told.get("wrong", ()), *_shown({"wrong": [x]})["wrong"]]})
        used = [n for i, n in enumerate(self.right().mats) if (self.mat == i).any()]
        for n in mats or {}:
            if n not in used:
                raise Wrong(f"mats has {n!r}, and no triangle is of it: there is {', '.join(used)}")
        mats = {n: {**self.looks.get(n, {}), **(mats or {}).get(n, {})} for n in used}
        if hides is not None:
            if not isinstance(hides, Mesh) or "hidden" not in vars(hides):      # a mesh has every other name for a call
                raise Wrong("write(hides=) is what body.under(coat, plate) gives")
            if hides.of.uv is None:
                raise Wrong("write(hides=): that body has no uv for the picture of what is hidden to lie in")
            if self.bones is None or self.bones.names != hides.of.bones.names:
                raise Wrong("write(hides=): this outfit hangs on other bones than the body it hides", "piece.hung(body) for each piece, and all of them added up")
        if jpeg is not None:
            _pillow(jpeg)
        seen = None
        if self.c is not None:
            # A .glb's material knows no colours by point; one that all points of a stuff have is its colour.
            # Those of a file that had them so go back as they came.
            lost, all_, dyed = [], self._shades(), [n for n in used if isinstance(x := mats[n].get("came"), _Came) and x.get("dyed")]
            for n in (n for n in used if n not in dyed and not {"color", "like", "glass"} & set(mats[n])):
                x = np.unique(all_[np.unique(self.f[self.mat == self.mats.index(n)])], axis=0)
                if len(x) == 1:
                    mats[n]["color"] = "#%02x%02x%02x" % tuple(x[0])
                else:
                    lost.append(n)
            if lost and stem.startswith(_FOLDER + "/"):
                # To be looked at it has them by point; what has a colour of its own stays as it is.
                seen, its = all_.copy(), np.isin(self.mat, [self.mats.index(n) for n in lost])
                seen[np.setdiff1d(self.f[~its], self.f[its])] = 255
            elif lost:
                self.told = _Seen(_shown({"wrong": [f"c: the colours by point of {', '.join(lost)} are not in {path}, and it is white: a file has them as a picture. Fix: "
                                              "m = m.unwrap(1024); m.looks = {.. \"color\": m.bake(want=\"color\")[\"color\"]}"]}))
            if dyed:
                its = self.f[np.isin(self.mat, [self.mats.index(n) for n in dyed])]
                seen = np.full_like(all_, 255) if seen is None else seen
                seen[its] = all_[its]
        for n in used:
            if "sheen_color" not in mats[n] and ("sheen" in mats[n] or "like" in mats[n]) and np.ndim(mats[n].get("color")) == 3 and self.uv is not None:
                mats[n]["sheen_color"] = _nap(self, n, mats[n]["color"])
            elif mats[n].get("strips") and not {"sheen", "sheen_color", "like"} & set(mats[n]) and np.ndim(mats[n].get("color")) == 3:
                own, hue = _gleam(mats[n], n)
                own.pop("specular")
                mats[n] = {**{k: x for k, x in mats[n].items() if k != "specular"}, **own, "sheen_color": hue}
        for x in (_unlooked(self, used, mats), _sunk(self, used), _lit_through(self, used, mats)):
            if x:
                self.told = _Seen({**self.told, "wrong": [*self.told.get("wrong", ()), *_shown({"wrong": [x]})["wrong"]]})
        for n in used:
            x = mats[n].get("color")
            if np.ndim(x) == 3 and getattr(x, "dtype", None) == np.uint8 and np.size(x) and np.max(x) == 1 and np.mean(x[::7, ::7] == 1) > .05:
                self.told = _Seen({**self.told, "wrong": [*self.told.get("wrong", ()), *_shown({"wrong": [f"{n}: its color is uint8 and goes up to 1 of 255: black. Fix: np.uint8(it * 255) of floats, or the floats as they are"]})["wrong"]]})
        a, says, pics = self._arrays("n", "mat"), "", {}
        if seen is not None:
            a["c"] = seen
        for i, n in enumerate(self.mats):
            says += _stuff(n, i, dict(mats.get(n, {})), pics)
        o = {"path": path, "name": os.path.basename(stem), "mats": self.mats, "materials": says or None, "sharp": sharp, "fades": pics.pop("fades", None)}
        if self.hairs and not stem.startswith(_FOLDER + "/"):      # who draws the hairs leaves out one node, the strips
            o["apart"] = [n for n in used if any(h["said"]["mat"] == n for h in self.hairs)]
        files = [a, pics]
        if self.bones is not None:
            b = self.bones
            if seen is not None and a.pop("c") is not None:
                pics["says"], o["dyed"] = np.float32(np.c_[_light(seen / 255.), np.ones(len(seen))]), True
            pics.update(up=b.up, at=b.at, turn=b.turn, j=np.asarray(self.joints, np.int64), w=np.asarray(self.weights, np.float32))
            o.update(bones=b.names, clips=list(clips or {}), shapes=list(shapes or {}), clip=[])
            for i, c in enumerate((clips or {}).values()):
                c = c if isinstance(c, dict) else {"turn": c}
                if set(c) - {"turn", "move", "fps", "loop", "shapes"} or (c.get("turn") is None and c.get("move") is None and not c.get("shapes")):
                    odd = [str(k) for k in c if k not in ("turn", "move", "fps", "loop", "shapes")]
                    raise Wrong(f"clips: {list(clips)[i]} has " + (f"{', '.join(odd[:4])}, which {'is a bone' if odd[0] in b.names else 'no clip has'}" if odd else "neither turn nor move"),
                                f'{{"turn": t, "move": m, "fps": 30, "loop": True}}: t[frame, bone] = (x, y, z) degrees, of shape (frames, {len(b)}, 3), a bone by its place in m.bones.names')
                t = np.asarray(c.get("turn"), np.float32) if c.get("turn") is not None else np.zeros((len(c["move"] if c.get("move") is not None else next(iter(c.get("shapes", {}).values()), ())), len(b), 3), np.float32)
                pics[f"turn{i}"] = _quat(t) if t.shape[-1] == 3 else t
                if c.get("move") is not None:
                    pics[f"move{i}"] = np.asarray(c["move"], np.float32)
                if c.get("shapes"):
                    pics[f"amount{i}"] = np.stack([c["shapes"].get(k, np.zeros(len(t), np.float32)) for k in shapes], 1)
                o["clip"].append({"fps": c.get("fps", 30), "loop": bool(c.get("loop", False))})
            for i, s in enumerate((shapes or {}).values()):
                pics[f"shape{i}"] = np.asarray(s, np.float32)
            if collide or sockets:
                raise Wrong("what has bones is collided with by its bones, in the engine, and a socket is a bone of it: leave out collide and sockets")
            if self.sockets and sockets is None and not stem.startswith(_FOLDER + "/"):
                self.told = {**self.told, "wrong": [*self.told.get("wrong", ()), *_shown({"wrong": [f".sockets, {', '.join(list(self.sockets)[:4])}: no socket is in a file with bones, where each is a bone. Fix: a bone of that name there, or m.sockets = {{}}"]})["wrong"]]}
        else:
            if clips or shapes:
                raise Wrong("clips and shapes go with bones: rig() first")
            own = not stem.startswith(_FOLDER + "/")
            sockets = self.sockets if sockets is None and own else sockets
            o["sockets"] = _plain(sockets) if sockets else None
            hulls = self.hulls if collide is None and own else self.collide(collide) if isinstance(collide, str) else [] if collide is None else collide
            if not isinstance(hulls, (list, tuple)) or not all(isinstance(h, Mesh) for h in hulls):
                raise Wrong(f"write: collide is {type(hulls).__name__ if not isinstance(hulls, (list, tuple)) else 'a list of ' + ', '.join(sorted({type(h).__name__ for h in hulls}))}", 'collide="mesh", "convex" "hull" "box" "ball" "capsule", or a list of meshes')
            if collide is None and own and (says := _hulls_off(self)):
                self.told = {**self.told, "wrong": [*self.told.get("wrong", ()), *_shown({"wrong": [says]})["wrong"]]}
            if hulls:
                at = np.cumsum([0] + [len(h.v) for h in hulls])
                files.append({"v": np.concatenate([h.v for h in hulls]).astype(np.float32), "f": np.concatenate([h.f + b for h, b in zip(hulls, at)]).astype(np.uint32), "each": np.array([[len(h.v), len(h.f)] for h in hulls], np.uint32)})
        if not stem.startswith(_FOLDER + "/") and not _saws_seen(self) and (saw := _sawn("write", self)):
            self.told = {**self.told, "wrong": [*self.told.get("wrong", ()), *_shown({"wrong": [saw]})["wrong"]]}
        if not stem.startswith(_FOLDER + "/"):
            for (n, k), (size, x) in list(_tries.items()):
                if any(np.shape(y)[:1] == (size,) and np.ndim(y) >= 2 for y in mats.get(n, {}).values()):
                    del _tries[n, k]
                    _heard.discard(x)
                    self.told = {**self.told, "wrong": [*self.told.get("wrong", ()), *_shown({"wrong": [f"{n}: {x}"]})["wrong"]]}
        done = [_job("write", [x for x in files if x], **o)["path"]]
        if not stem.startswith(_FOLDER + "/"):
            _unjudged(self, mats)
        _put_back(_real(done[0]), mats)
        if _came and not stem.startswith(_FOLDER + "/"):
            _as_came(_real(done[0]))
        if jpeg is not None:
            _as_jpeg(_real(done[0]), int(jpeg))
        if not stem.startswith(_FOLDER + "/") and (large := _large(done[0], jpeg)):
            self.told = {**self.told, "wrong": [*self.told.get("wrong", ()), *_shown({"wrong": [large]})["wrong"]]}
        if not stem.startswith(_FOLDER + "/"):
            done += self._groomed(stem) + _swung(self, stem)
            if hides is not None:
                done.append(f"{stem}_Hides.png")
                _png(_real(done[-1]), np.repeat(_hides(hides.of, hides.hidden)[..., None], 3, 2))
        own = far is not None and not isinstance(np.atleast_1d(far)[0], Mesh)
        away = self._far(far, 50, mats) if own else list(far or [])
        for i, (m, near) in enumerate(zip(away, [self, *away])):
            if len(m.f) > 1.02 * len(near.f):
                self.told = {**self.told, "wrong": [*self.told.get("wrong", ()), *_shown({"wrong": [f"far: number {i + 1} has {len(m.f)} triangles and the nearer one {len(near.f)}. Fix: each farther one sparser, far=(.5, .2, .05)"]})["wrong"]]}
        for i, m in enumerate(away):
            # The nearest one's pictures serve them all.
            plain = {n: {x: y for x, y in mats.get(n, {}).items() if np.ndim(y) < 2} for n in {m.mats[k] for k in np.unique(m.mat)}}
            for n, x in plain.items():
                if "came" in x:
                    x["came"] = _Came({**x["came"], "pics": {}, "wraps": {}})
                # But what is seen through is so in its own file too.
                x.update({k: 1. if k == "glass" else float(_plane(n, k, mats[n][k]).mean()) for k in ("glass", "sheer") if np.ndim(mats.get(n, {}).get(k)) >= 2})
            done += m.copy(looks={}, c=None, hairs=[], hulls=[], sockets={}, sways=[], sway=None, loose=None).write(f"{stem}_LOD{i + 1}.glb", plain, clips=clips, shapes=self._shapes_on(m, shapes, i + 1), sharp=sharp, jpeg=jpeg)
        return done

    def __getitem__(self, on):
        """Those of its triangles, with their points and all that is theirs: m[m.mat == 2], m["Iron"], m[low.part == 3]."""
        self.right()
        if isinstance(on, str):
            if on not in self.mats:
                raise Wrong(f"m[{on!r}]: there is no stuff of that name, there is {', '.join(self.mats)}")
            on = self.mat == self.mats.index(on)
        on = np.asarray(on)
        if on.dtype == bool and on.shape != (len(self.f),) or on.ndim != 1 or on.dtype.kind not in "biu":
            raise Wrong(f"m[on]: on is {on.shape} of {on.dtype}, and it says which triangles, ({len(self.f)},) of True and False, or their numbers")
        if on.dtype != bool and len(on) and not -len(self.f) <= on.min() <= on.max() < len(self.f):
            raise Wrong(f"m[on]: there are {len(self.f)} triangles, and on names {on.max() if on.max() >= len(self.f) else on.min()}")
        f = self.f[on]
        if not len(f):
            raise Wrong("m[on]: none of its triangles is among those")
        use, f = np.unique(f, return_inverse=True)
        o = Mesh(self.v[use], f.reshape(-1, 3), mat=self.mat[on], mats=self.mats, bones=self.bones, **{k: np.asarray(x)[use] for k in ("c", "joints", "weights") if (x := getattr(self, k)) is not None},
                 **{k: x[on] for k in ("uv", "n") if (x := getattr(self, k)) is not None}, _sure=True)
        if self.hulls or "unhulled" in vars(self):
            o.unhulled = True
        o.sockets = dict(self.sockets)
        o.clips, o.lent, o.looks = self.clips, dict(self.lent), {k: x for k, x in self.looks.items() if (o.mat == self.mats.index(k)).any()} if set(self.looks) <= set(self.mats) else dict(self.looks)
        o.shapes = {k: np.asarray(x)[..., use, :] for k, x in self.shapes.items()}
        if self.sways:
            o.sways, o.sway, o.loose = self.sways, self.sway[use], self.loose[use]
        return o

    __iter__ = None     # m[on] is no row of it

    def _only(self, on):
        """Its triangles where `on` says so, with all its points; None when there are none."""
        return self.copy(f=self.f[on], mat=np.asarray(self.mat)[on], **{k: getattr(self, k)[on] for k in ("uv", "n") if getattr(self, k) is not None}) if on.any() else None

    def _groomed(self, stem):
        """Its real hairs beside its .glb, as an engine reads them, and what is in them."""
        if not self.hairs:
            _ungroomed(stem)
            return []
        a = {k: np.concatenate([h[k] for h in self.hairs]) for k in ("hair_many", "hair_at", "hair_wide", "hair_color")}
        a["hair_group"] = np.repeat(np.arange(len(self.hairs), dtype=np.uint32), [len(h["hair_many"]) for h in self.hairs])
        file, name = f"{stem}_Groom.abc", f"{stem}_Groom.json"
        _job("groom", [a], path=file)
        if len(self.hairs) > 1 and not stem.startswith(_FOLDER + "/") and not any("hidden by the hair along it" in x for x in self.told.get("wrong", ())):      # several calls together hide what none does alone
            on = ~np.isin(self.mat, [i for i, n in enumerate(self.mats) if any(h["said"]["mat"] == n for h in self.hairs)])
            r = _job("sunk", [{"v": self.v, "f": self.f[on].astype(np.uint32), **self._painted_on()}, {k: a[k] for k in ("hair_many", "hair_at", "hair_wide", "hair_color")}]) if on.any() else {}
            if r.get("wrong"):
                self.told = {**self.told, "wrong": [*self.told.get("wrong", ()), *_shown(r)["wrong"]]}
        with open(_real(name), "w") as f:
            json.dump({"strands": len(a["hair_many"]), "points": len(a["hair_at"]), "mb": round(os.path.getsize(_real(file)) / 1e6, 2), "file": os.path.basename(file), "strips": list(dict.fromkeys(h["said"]["mat"] for h in self.hairs)), "groups": [{**h["said"], "own": True} for h in self.hairs]}, f)
        return [file, name]

    def _shapes_on(self, far, shapes, i):
        """Shapes of this one's points at those of a sparser version, which knows where on this one they are."""
        if not shapes:
            return None
        if len(far.v) == len(self.v) and np.abs(far.v - self.v).max() < 1e-6:
            return shapes
        of = far.__dict__.get("whence")
        # Of another mesh than this one its points would lie elsewhere.
        if of is None or of[0].max() >= len(self.v) or np.median(np.linalg.norm(far.carried(self.v) - far.v, axis=1)) > .02 * np.linalg.norm(np.ptp(self.v, 0)):
            _shown({"wrong": [f"shapes: far[{i - 1}] is not made of this mesh, so {', '.join(shapes)} are not in its file. Fix: far=[.5, .2], or m.far(..) of this one"]})
            return None
        return {n: far.carried(np.asarray(s, np.float32)) for n, s in shapes.items()}

    def _filed(self, use, mats, hairs=False, clips=None, shapes={}):
        name = _path(".glb", "SM_" if self.bones is None else "SK_")
        try:
            self.write(name, mats, clips=clips or {}, shapes=None if any(isinstance(x, dict) and x.get("shapes") for x in (clips or {}).values()) else shapes)
            if hairs:
                self._groomed(name[:-4])
            return use(name)
        finally:
            _gone([name])
            _ungroomed(name[:-4])
            _forgotten(os.path.basename(name)[:-4])

    def _seen(self, op, mats, options):
        def one(p):
            self.told = a = _Seen(ask(op, path=p, **options))
            _offs(a)
            try:
                return picture(a["path"])
            finally:
                _gone(x for x in (a["path"], a.get("preview")) if x)
        return self._filed(one, mats, op == "view" and options.get("hair") != "strips", {n: self._clip(n)} if isinstance(n := options.get("clip"), str) else None)

    def check(self, mats=None, **options):
        """What is wrong with it as a game's model, worst first, a list of lines; empty when nothing is."""
        _raggedly()
        def one(p):
            self.told = a = _Seen(ask("check", path=p, **options))
            _sheets(a, os.path.basename(p)[:-4])
            # Of what has bones the body, what it is as a shape, and each clip have lists of their own.
            all_ = [(c.get("clip"), x) for c in (a, a.get("shape") or {}, *a.get("clips", [])) for x in c.get("findings", [])]
            all_.sort(key=lambda x: not (x[1].startswith("ERROR ") if isinstance(x[1], str) else x[1].get("severity") == "error"))
            lines = [x if isinstance(x, str) else f"{f'{c}: ' if c else ''}{x['check']}: {x['message']}" + (f". Fix: {x['fix']}" if x.get("fix") else "") for c, x in all_]
            lines = [_turn_words(x.replace(os.path.basename(p)[:-4], "SM_Mesh")) for x in lines]
            a["wrong"] = [*(a.get("wrong") or ()), *lines]
            return lines
        return self._filed(one, mats)

    def look(self, view=None, mats=None, name=None, **options):
        """A quick look at all of it, (h, w, 3) uint8, lit and as clay: view "front" "3/4" "below" [turn, tilt] or a list; near= show= light= size= photo= as `look` takes them. What is
        wrong with it is said, and in told["wrong"]. name="SM_Bell": one that is known again, so its cameras stay, and before=True lays the last look beside.
        sheets=[4, .5]: two pictures instead, all of it as a stranger sees it from 4 m, bare and black, over how it was before (with a name), and the eight places to judge at .5 m.
        words="what it is, how it is used": a folder for a fresh agent, who sees what its maker no longer does: its pictures and the question; where it is comes back."""
        if name is None and (options.get("before") or np.shape(options.get("near")) == (2,) and not isinstance(options["near"][0], str)):
            raise Wrong("before= and near=[px, py] are of the last look, and a mesh with no name has none", 'the same name each time: look(name="SM_Bell", before=True)')
        if name is not None and (not name or os.path.basename(name) != name):
            raise Wrong(f"name={name!r}: a name such as SM_Bell, of no folder")
        _raggedly()
        rel = _path(".glb", "SM_" if self.bones is None else "SK_") if name is None else f"{_FOLDER}/{name}.glb"
        stem = os.path.basename(rel)[:-4]
        try:
            os.makedirs(_real(_FOLDER), exist_ok=True)
            was, self.told = self.told, {}
            try:
                self.write(rel, mats, clips={}, shapes={})
                if options.get("hair") != "strips":
                    self._groomed(rel[:-4])
            finally:
                own, self.told = self.told.get("wrong", ()), was
            try:
                a = ask("look", path=rel, **({} if view is None else {"from_": view}), **options)
            except Wrong as e:
                raise Wrong(e.why, "that is an option of m.view(), the picture alone: overlay= clip= time= across= size=" if "no option" in e.why or e.why.startswith("size is") else e.fix) from None
            if "folder" in a:
                if name is None:
                    was, a["folder"] = a["folder"], ".relay-art/look/SM_Mesh-stranger"
                    shutil.rmtree(_real(a["folder"]), ignore_errors=True)
                    os.replace(_real(was), _real(a["folder"]))
                print(f"relay_art: {a['folder']}: {a['next']}", file=sys.stderr, flush=True)
                return a["folder"]
            self.told = _Seen(_shown({**a, "wrong": [_turn_words(x.replace(stem, "SM_Mesh") if name is None else x) for x in (*own, *a.get("wrong", ()))]}))
            _sheets(self.told, stem if name is None else None)
            if "path" not in a:             # sheets=: those two alone
                return picture(self.told["whole"]), picture(self.told["nearest"])
            seen = picture(a["path"])
            if "whole" not in self.told and not options.get("near"):
                _unjudged(self, mats)
            if name is None:
                del self.told["path"]       # it is gone at once
            return seen
        finally:
            _gone([rel])
            _ungroomed(rel[:-4])
            if name is None:
                _forgotten(stem)

    def view(self, view=None, mats=None, **options):
        """The picture alone, large, of what you name: overlay= "uv" "clay" "faults" .., near= [x, y, z, metres wide], clip= time= size= as `view` takes them; view as in look().
        photo="photo/1.jpg", camera="view.json" (or what stands in it): the photo with its outline on it, and it beside, as seen from there.
        A picture is as high as the thing is from there: a list of views comes as one picture, and high=900 gives each so many rows, to be joined by np.concatenate([..], 1)."""
        if isinstance(options.get("camera"), os.PathLike):
            options["camera"] = os.fspath(options["camera"])
        _raggedly()
        high, options = options.get("high"), {k: x for k, x in options.items() if k != "high"}
        if high is not None and not (isinstance(high, (int, np.integer)) and 64 <= high <= 2048):
            raise Wrong(f"view: high is {high!r}, and it is how many rows the picture gets, 64 to 2048")
        one = {**({} if view is None else {"from_": view}), **options}
        o = self._seen("view", mats, one)
        if high is None:
            return o
        for _ in range(4):
            if len(o) <= high:
                break
            one["size"] = max(64, int(one.get("size", 768) * min(high / len(o), .98)))
            o = self._seen("view", mats, one)
        # Its own ground above and below.
        full = np.empty((high, *o.shape[1:]), o.dtype)
        full[:] = o[-1, 0]
        o = o[:high]
        full[(high - len(o)) // 2:][:len(o)] = o
        return full

    def render(self, mats=None, **options):
        """A finished picture, path traced: light= floor= camera= size= as `render` takes them; draft=True is soon there."""
        return self._seen("render", mats, options)


_EDGES = [(a, a | 1 << k, k) for k in range(3) for a in range(8) if not a >> k & 1]       # of a cell: from corner to corner, along which way; corner bits x y z


def _patches():
    """For each of 256 cells, by which corners are inside: how many sheets go through it, and on which of them each of its 12 edges lies (-1: none crosses)."""
    of = np.full((256, 12), -1, np.int8)
    many = np.zeros(256, np.int8)
    face = [[[i for i, (a, b, _) in enumerate(_EDGES) if a >> k & 1 == s and b >> k & 1 == s] for s in (0, 1)] for k in range(3)]
    for c in range(256):
        cut = [i for i, (a, b, _) in enumerate(_EDGES) if (c >> a & 1) != (c >> b & 1)]
        up = {i: i for i in cut}

        def head(i):
            while up[i] != i:
                i = up[i]
            return i
        for on in (x for two in face for x in two):
            x = [i for i in on if i in up]
            # Four crossings on one side: each corner that is inside is cut off by itself, seen from either cell alike.
            for i, j in ((i, j) for i in x for j in x if i < j):
                if len(x) == 2 or any(c >> k & 1 for k in {*_EDGES[i][:2]} & {*_EDGES[j][:2]}):
                    up[head(i)] = head(j)
        heads = sorted({head(i) for i in cut})
        many[c] = len(heads)
        for i in cut:
            of[c, i] = heads.index(head(i))
    return many, of


_misses = {}                     # of each smax(): True where it cut in any surface() of this run, else what to say of it when the run ends: a form skinned in pieces is cut in one of them
_cell = None                     # while surface() asks a form: how wide its cells are
_cuts = None                     # while surface() asks a form: of each smax() in it, by its line in the maker's code, whether either of its two does anything, and how nearly it does


def _noted(key, a, b, r):
    """What a cut does, seen from the places a form is asked at."""
    with _turn_of:
        _noted_(key, a, b, r)


def _noted_(key, a, b, r):
    of, cell = _cuts["of"], _cuts["cell"]
    a, b = np.asarray(a), np.asarray(b)
    if of.get(key) is True or a.shape != b.shape or not a.size:
        if a.shape != b.shape:
            of[key] = True
        return
    o = of.setdefault(key, [False, False, np.inf, np.inf, 0., np.zeros(0), np.zeros(0)])
    for k, (x, y) in enumerate(((a, b), (b, a))):
        if not o[k]:
            o[k] = bool(((x < 0) & (y > 0)).any())
            near = np.abs(x) < 1.5 * cell
            if near.any():
                o[2 + k] = min(o[2 + k], float((x[near] - y[near]).min()))
                near = np.abs(x) < .3 * cell
                o[5 + k] = np.sort(np.r_[o[5 + k], _f64(x[near] - y[near])])[:64]
    o[4] = max(o[4], float(np.max(r)))
    if o[0] and o[1]:
        of[key] = True


def _missed(size, cell):
    """Of those, what to say at the end: one whose cut comes near the skin and never through it. Where that skin is none of this form's, as it is left for another piece, few places near it are asked."""
    for key, o in _cuts["of"].items():
        if o is True or o[0] and o[1]:
            _misses[key] = True
        if o is True or o[0] == o[1]:
            continue
        gap, close = (o[2], o[5]) if not o[0] else (o[3], o[6])
        if max(1.5 * cell, o[4]) < gap < min(.03 * size, 8 * cell) and (close < gap + 2 * cell).sum() >= 24:
            name, line = key
            _misses.setdefault(key, f"surface: the smax() in line {line} of {os.path.basename(name)} cuts nothing: what it is to cut with stays {gap * 1e3:.2g} mm off the skin all over. "
                   f"Fix: move it in, or make it larger, by more than that")


_ragged = {}                     # of each drawn wrinkle too narrow for its cells: what to say of it, and where it was made; None: told, or made on finer cells too, as a head is beside the rough body that is cut away under it


def _raggedly():
    for k, x in _ragged.items():
        if x:
            _ragged[k] = None
            if x[0] not in _heard:
                _heard.add(x[0])
                print(f"relay_art{', ' if x[1] else ''}{x[1]}: {_short(x[0])}", file=sys.stderr, flush=True)


def _line_said(what, name, line):
    """Whether this was said of this line of this file in an earlier run already, whatever number it has now: a guard somebody put there knowingly."""
    at, now = _real(".relay-art/lines-said.json"), time.time()
    key = f"{what} {os.path.basename(name)} {hashlib.sha1((linecache.getline(name, line).strip() or str(line)).encode()).hexdigest()[:12]}"
    try:
        with open(at) as f:
            had = {k: x for k, x in json.load(f).items() if now - x < 86400}
    except (OSError, ValueError, AttributeError, TypeError):
        had = {}
    if key in had:
        return True
    try:
        os.makedirs(os.path.dirname(at), exist_ok=True)
        with open(at + ".new", "w") as f:
            json.dump({**had, key: now}, f)
        os.replace(at + ".new", at)
    except OSError:
        pass
    return False


@atexit.register
def _at_end():
    _raggedly()
    _saws_seen()
    wrong = [x for (name, line), x in _misses.items() if x is not True and not _line_said("smax", name, line)]
    _misses.clear()
    if wrong:
        _shown({"wrong": wrong})


_LOT = 1 << 16                   # places at a time: what numpy works on stays near the processor
_turn_of = threading.RLock()


def _same_sums(a, b):
    a, b = ([np.asarray(y) for y in (x if isinstance(x, tuple) else (x,))] for x in (a, b))
    return len(a) == len(b) and all(np.array_equal(x, y, equal_nan=x.dtype.kind == "f" and y.dtype.kind == "f") for x, y in zip(a, b))


def _beside_itself(f, lots):
    """Whether f gives the same when it runs twice at once: a few places of two lots, by two threads that take turns after each single step of the maker's own code. So what one call writes down and
    reads again the other has written over in between, every time; left to themselves they meet only now and then, and what comes of it is a wrong shape that nothing tells of."""
    few = [tuple(a[:k] for a in x) for x, k in zip((lots[0], [a[::-1] for a in lots[1]]), (131, 127))]
    try:
        alone = [f(*x) for x in few]
    except Exception:
        return True                 # so few are not enough for it: the first whole lots tell
    ours = (__file__, os.path.dirname(os.__file__) + os.sep, os.path.dirname(np.__file__) + os.sep, "<frozen")
    turn, now = threading.Condition(), types.SimpleNamespace(who=0, left=6000, late=0, done=[False, False])
    o, where = [None, None], [contextvars.copy_context() for _ in few]

    def steps(me):
        def one(frame, what, _):
            frame.f_trace_opcodes = True            # again: said only as it is entered, Python tells of no steps the first time
            if what == "opcode" and now.left > 0 and not now.done[1 - me]:
                with turn:
                    now.left -= 1
                    now.who = 1 - me
                    turn.notify_all()
                    # The other may be at something long, or wait for a lock of the maker's that this one has.
                    if not turn.wait_for(lambda: now.who == me or now.done[1 - me] or now.left <= 0, .1):
                        now.late += 1
                        now.left = 0 if now.late > 1 else now.left
            return one

        def enters(frame, what, _):
            if frame.f_code.co_filename.startswith(ours):
                return None
            frame.f_trace_opcodes = True
            return one
        return enters

    def runs(me):
        _mine.share = 1
        sys.settrace(steps(me))
        try:
            o[me] = (f(*few[me]),)
        except Exception:
            pass
        finally:
            sys.settrace(None)
            with turn:
                now.done[me] = True
                turn.notify_all()
    both = [threading.Thread(target=where[i].run, args=(runs, i), daemon=True) for i in (0, 1)]
    for x in both:
        x.start()
    for x in both:
        x.join()
    return all(x is not None and _same_sums(x[0], y) for x, y in zip(o, alone))


def _at_once(f, lots, known):
    """f(*lot) of each, in their order: on all threads, for numpy lets others work while it reckons. An f that writes down something of its own between two steps of it, and so gives other numbers
    when it runs beside itself, is found before the first time and runs alone: known, a list, keeps which."""
    try:
        threads = 1 if len(lots) < 2 or getattr(_mine, "share", 0) else _sums()[1]
    except Wrong:
        threads = 1
    many = min(threads, len(lots), 8)
    if many > 1 and not known and not _beside_itself(f, lots):
        known.append(False)
    if many < 2 or known == [False]:
        return [f(*x) for x in lots]

    def one(x):
        _mine.share = max(1, threads // many)
        return f(*x)
    with concurrent.futures.ThreadPoolExecutor(many) as on:
        jobs = [on.submit(contextvars.copy_context().run, one, x) for x in lots]
        try:
            o = [x.result() for x in jobs]
        except Exception:
            o = None
        finally:
            for x in jobs:
                x.cancel()
    if o is None and known:
        # What is wrong with it is wrong alone too; if it is not, it is not to run beside itself.
        o = [f(*x) for x in lots]
        known[:] = [False]
    if not known:
        again = f(*lots[1])
        same = o is not None and _same_sums(o[1], again)
        known.append(same)
        if not same:
            return [f(*x) for x in lots]
    return o


def lots(f, *arrays, many=_LOT):
    """f(*arrays) of a long list of places or pixels, some at a time and on all threads, joined again: part, tone = ra.lots(my_paint, p, n, ao). Each array has one row a place, (n, ..), or all are
    pictures, (h, w, ..), cut by rows; f gives one array or several, as long as what it was given. Yours may ask nothing of all of them together, as their mean is."""
    x = [np.asarray(a) for a in arrays]
    if not x or any(not a.ndim or len(a) != len(x[0]) for a in x):
        raise Wrong(f"lots: arrays of {', '.join(str(a.shape) for a in x) or 'nothing'}: each has one row for each place, as many as the others")
    step = max(1, int(many) // max(1, max(a.size // max(1, len(a)) // (a.shape[-1] if a.ndim > 1 else 1) for a in x)))
    def lean(*lot):
        """What was asked in float32 is not kept in float64 for a constant of it being so: of a picture of 4096 that is 0.2 GB a colour."""
        o = f(*lot)
        o = [np.asarray(a) for a in o] if isinstance(o, tuple) else np.asarray(o)
        return tuple(a.astype(np.float32) if a.dtype == np.float64 else a for a in o) if isinstance(o, list) else o.astype(np.float32) if o.dtype == np.float64 else o
    fine = any(a.dtype in (np.float64, np.longdouble) for a in x) or all(a.dtype.kind != "f" for a in x)
    o = _at_once(f if fine else lean, [tuple(a[i:i + step] for a in x) for i in range(0, max(len(x[0]), 1), step)], [])
    several = isinstance(o[0], tuple)
    for i, y in enumerate(o):
        y, rows = [np.asarray(a) for a in (y if several else (y,))], min(step, len(x[0]) - i * step)
        if any(not a.ndim or len(a) != rows for a in y):
            raise Wrong(f"lots: f gave {', '.join(str(a.shape) for a in y)} for {rows} rows, and it is to give one row for each")
    return tuple(np.concatenate(a) for a in zip(*o)) if several else np.concatenate(o)


def _turned(i, by):
    """The i-th of numbers 0 to 1 that fill it evenly however many are taken (van der Corput)."""
    x, of = 0., 1.
    while i:
        of /= by
        x, i = x + of * (i % by), i // by
    return x


def glowing(light, lo, hi, mat="Glow", cards=64, size=1024, power=1, hides=.3):
    """Light in the air that is brighter the more of it the eye looks through, from every side: a flame, sparks' glow, lit mist. light(p) gives how much there is at places (n, 3), or its colour
    (n, 3), 0 to 1 as light is added up; 0 at the walls of lo..hi. A Mesh of see-through cards that cut through it, its pictures in .looks: m = m + ra.glowing(f, lo, hi, power=12). power: how
    bright its brightest line is, hides: how much of what is behind is lost there. Shells inside one another show their steps; this has none."""
    lo, hi = (np.asarray(x, np.float64).reshape(-1) for x in (lo, hi))
    if lo.shape != (3,) or hi.shape != (3,) or not (hi > lo).all():
        raise Wrong(f"glowing: lo={lo.tolist()} hi={hi.tolist()}: two corners of the room it is in, (x, y, z) metres, hi above lo in all three")
    if not 8 <= cards <= 512 or not 128 <= size <= 8192 or not 0 < hides <= 1 or not power > 0:
        raise Wrong(f"glowing: cards={cards} size={size} power={power} hides={hides}: 8 to 512 cards on a picture of 128 to 8192, power over 0, hides over 0 and up to 1")
    mid, half = (lo + hi) / 2, (hi - lo) / 2

    def says(p):
        x = np.asarray(light(p), np.float64)
        if x.shape not in ((len(p),), (len(p), 1), (len(p), 3)) or not np.isfinite(x).all() or x.min(initial=0) < 0:
            raise Wrong(f"glowing: light gave {x.shape} for {p.shape} places" + (", and it is to be one number or one colour each" if x.shape[:1] != (len(p),) or x.ndim > 2 or x.shape[-1:] not in ((1,), (3,), (len(p),)) else
                        f" from {np.nanmin(x):.3g} to {np.nanmax(x):.3g}: it is 0 or more"))
        return np.float32(np.broadcast_to(x.reshape(len(p), -1), (len(p), 3)) * (np.abs(p - mid) <= half).all(1)[:, None])
    at = lambda p: lots(says, p.reshape(-1, 3)).reshape(p.shape)
    grid = np.stack(np.meshgrid(*(np.linspace(a, b, 65)[:-1] + (b - a) / 128 for a, b in zip(lo, hi)), indexing="ij"), -1)
    there = at(grid)
    if not there.any():
        raise Wrong("glowing: light is 0 everywhere between lo and hi")
    wrong = []
    if there.max() > 20:
        wrong.append(f"glowing: light goes up to {there.max():.3g}, and it is 0 to 1: all of it comes out white. Fix: / 255 if it is a picture's; how bright it is: power=")
    wall = max((float(at(np.stack(np.meshgrid(*[np.linspace(lo[i], hi[i], 33) if i != k else [(lo, hi)[s][k] * (1 - 1e-6) + mid[k] * 1e-6] for i in range(3)], indexing="ij"), -1)).max()), f"{'xyz'[k]} = {(lo, hi)[s][k]:.4g}") for k in range(3) for s in (0, 1))
    if wall[0] > .1 * there.max():
        wrong.append(f"glowing: at the wall {wall[1]} there is still {100 * wall[0] / there.max():.0f} % of its brightest light, and it is cut off there, straight. Fix: a larger lo..hi, or light that falls to 0 before it")
    if wrong:
        _shown({"wrong": wrong})
    # Planes of every way and place, each with what the light is on it, add up along any line to what there is of it on that line (Crofton). Even in a room as wide as it is high, so that
    # most stand along what is long; a plane stays one when that room is drawn out again.
    by, lit = half / half[:2].max(), (grid[there.max(-1) > 0] - mid)
    z, a = (np.array([_turned(i + 1, k) for i in range(cards)]) for k in (2, 3))
    n = np.stack([np.sqrt(1 - z * z) * np.cos(2 * np.pi * a), np.sqrt(1 - z * z) * np.sin(2 * np.pi * a), z], 1)
    # Half of them even, half where the light is, each layer along its length as much as any other, or a thin tip is a few stripes; where they lie closer each is the less.
    shine, along = there.max(-1)[there.max(-1) > 0], int(np.argmax(half))
    layer = np.clip(np.int64((lit[:, along] / half[along] + 1) * 32), 0, 63)
    shine = shine / np.bincount(layer, shine, 64)[layer]
    off, each = np.zeros(cards), np.zeros(cards)
    for k, x in enumerate(((lit / by) @ n.T).T):
        h, e = np.histogram(x, 48, weights=shine)
        h = .5 / 48 + .5 * h / h.sum()
        c, u = np.append(0, np.cumsum(h)), (k + .5) * .6180339887498949 % 1
        off[k] = np.interp(u, c, e)
        each[k] = (e[-1] - e[0]) / 48 / h[min(np.searchsorted(c, u, "right") - 1, 47)] / cards
    way = np.stack([np.cos(t := np.arange(24) * np.pi / 24), np.sin(t), 0 * t], 1)
    each /= np.abs(way @ n.T).mean()
    n /= by
    long_ = np.linalg.norm(n, axis=1)
    n, off = n / long_[:, None], off / long_
    side = int(np.ceil(np.sqrt(cards)))
    px, edge, v, uv, places, kept = size // side, 2, [], [], [], []
    t = (np.arange(px) + .5 - edge) / (px - 2 * edge)
    for k in range(cards):
        u = np.cross([0, 0, 1.], n[k]) if abs(n[k, 2]) < .99 else np.array([1., 0, 0])
        u /= np.linalg.norm(u)
        w, o, reach = np.cross(n[k], u), mid + n[k] * off[k], np.linalg.norm(half)
        q = lit - n[k] * off[k]
        q = q[np.abs(q @ n[k]) < np.linalg.norm(half) / 20]                 # where on it there is light, first from the grid and then looked at itself
        if not len(q):
            continue
        x0, x1 = (np.clip(np.array([f(q @ u), f(q @ w)]) + s * reach / 20, -reach, reach) for f, s in ((np.min, -1), (np.max, 1)))
        g = [np.linspace(x0[j], x1[j], 64) for j in (0, 1)]
        on = at(o + g[0][None, :, None] * u + g[1][:, None, None] * w).max(-1) > 0
        if not on.any():
            continue
        cell, yy, xx = (x1 - x0) / 63, np.flatnonzero(on.any(1)), np.flatnonzero(on.any(0))
        x0, x1 = x0 + np.array([xx[0] - 1, yy[0] - 1]) * cell, x0 + np.array([xx[-1] + 1, yy[-1] + 1]) * cell
        places.append(o + (x0[0] + t * (x1 - x0)[0])[None, :, None] * u + (x0[1] + (1 - t) * (x1 - x0)[1])[:, None, None] * w)
        v += [o + x * u + y * w for x, y in ((x0[0], x0[1]), (x1[0], x0[1]), (x1[0], x1[1]), (x0[0], x1[1]))]
        cx, cy = len(kept) % side * px, len(kept) // side * px
        uv += [((cx + edge + x * (px - 2 * edge)) / size, 1 - (cy + edge + (1 - y) * (px - 2 * edge)) / size) for x, y in ((0, 0), (1, 0), (1, 1), (0, 1))]
        kept.append(k)
    if not kept:
        raise Wrong("glowing: no card of it meets any light: it is a few specks in a large room", "lo and hi close round what there is")
    most = max((there.sum(j).max(initial=0) * (hi - lo)[j] / 64) for j in (0, 1))
    sent = at(np.array(places)) * each[kept][:, None, None, None] / most
    top = sent.max(-1)
    # What it hides in whole steps of a picture, and its light the exact rest of that; where it has less light than one step takes away it is not there.
    a = np.ceil(np.clip(top * hides, 0, 1) * 255) * (top * max(power, 1) > .6 / 255)
    sent = np.where(a[..., None] > 0, sent * 255 / np.maximum(a, 1)[..., None], 0)
    peak = float(sent.max())
    if not peak > 0:
        raise Wrong(f"glowing: with power={power} and cards={cards} each card has less light than a picture can say", "more power=, or fewer cards=")
    sheet, there = np.zeros((size, size, 3), np.uint8), np.zeros((size, size), np.uint8)
    for j in range(len(kept)):
        y, x = np.s_[j // side * px:(j // side + 1) * px], np.s_[j % side * px:(j % side + 1) * px]
        c = sent[j] / peak
        sheet[y, x] = np.rint(np.where(c <= .0031308, c * 12.92, 1.055 * np.maximum(c, 1e-7) ** (1 / 2.4) - .055).clip(0, 1) * 255)
        there[y, x] = a[j]
    f = (np.array([[0, 1, 2], [0, 2, 3]])[None] + 4 * np.arange(len(kept))[:, None, None]).reshape(-1, 3)
    o = Mesh(np.float32(v), f, uv=np.float32(uv)[f], mat=mat)
    o.looks = {mat: {"glow": sheet, "sheer": 255 - there, "power": round(peak * power, 4)}}
    return o


def _asks(who, f, lo, hi):
    """f in lots, each answer looked at; and the same with what is outside of lo..hi cut off."""
    def some(q):
        _by_cells.on = True         # what it asks of noise is for the cells it was given, and for no picture
        try:
            x = np.asarray(f(q), np.float64)
        finally:
            _by_cells.on = False
        if x.shape != (len(q),):
            raise Wrong(f"{who}: f gave {x.shape} for {q.shape} places, and it is to be one number each")
        if np.isnan(x).any():
            raise Wrong(f"{who}: f is NaN at {q[_first(np.isnan(x))[0]].round(4).tolist()}")
        return x
    known = []

    def says(p):
        o = _at_once(some, [(p[i:i + _LOT],) for i in range(0, len(p), _LOT)], known)
        return np.concatenate(o) if o else np.zeros(0)

    def at(p):
        return np.maximum(says(p), np.maximum(lo - p, p - hi).max(1)) if len(p) else np.zeros(0)
    return says, at


def _lost(says, o, cell):
    """Where a wall of f is not there in the mesh, thinner than its cells: (where, how thick, the share of such places), or None. From where the mesh is thinner than a cell the
    middle of that wall is followed two and three cells on: f says it goes on there, and a ray across it goes through, or meets a shard that lies elsewhere."""
    v, f = o.v, o.f
    if len(f) < 20:
        return None
    at = np.arange(len(v))
    if len(at) > 30000:
        at = np.sort(np.random.default_rng(1).choice(at, 30000, replace=False))
    t = _f64([[1, 1, 1], [1, -1, -1], [-1, 1, -1], [-1, -1, 1]]) * .05 * cell

    def rise(p):                # which way f grows there, and how fast: shards say nothing of how the wall lies
        g = says((p[:, None] + t).reshape(-1, 3)).reshape(-1, 4) @ t / (4 * (.05 * cell) ** 2)
        fast = np.linalg.norm(g, axis=1)
        return g / np.maximum(fast, 1e-30)[:, None], fast
    up = rise(v[at])[0]
    steps = np.linspace(.05, 1.75, 18)

    def thick(p, up):           # how deep it is right under the skin, in cells; 9 where more than 1.75, or nothing
        y = says((p[:, None] - up[:, None] * (steps * cell)[:, None]).reshape(-1, 3)).reshape(len(p), -1) < 0
        return np.where(y[:, 0] & ~y.all(1), steps[np.argmin(y, 1)], 9.)
    w = thick(v[at], up)
    at, w, up = at[w < 1.7], w[w < 1.7], up[w < 1.7]
    if not len(at):
        return None
    if len(at) > 3000:
        i = np.sort(np.random.default_rng(2).choice(len(at), 3000, replace=False))
        at, w, up = at[i], w[i], up[i]
    # A wall looks the other way on its other side; the rim of a thick thing, seen aslant, does not.
    back, steep = rise(v[at] - up * (w * cell)[:, None])
    on = np.einsum("ij,ij->i", back, up) < -.85
    at, w, steep, u = at[on], w[on], steep[on], up[on]
    if not len(at):
        return None
    p = v[at] - u * (.5 * w * cell)[:, None]
    a = np.cross(u, np.eye(3)[np.abs(u).argmin(1)])
    a /= np.maximum(np.linalg.norm(a, axis=1, keepdims=True), 1e-30)
    b = np.cross(u, a)
    c = .5 ** .5
    ways = np.stack([a, b, -a, -b, (a + b) * c, (a - b) * c, (b - a) * c, -(a + b) * c], 1)
    # The middle of the wall: where f is least, a little over and under.
    off = np.linspace(-.96, .96, 13)
    q = (p[:, None, None, None] + ways[:, :, None, None] * (np.array([2., 3.]) * cell)[:, None, None] + u[:, None, None, None] * (off * cell)[:, None]).reshape(-1, 13, 3)
    y = says(q.reshape(-1, 3)).reshape(-1, 13)
    k = y.argmin(1)
    i = np.flatnonzero((y.min(1) < -.3 * np.repeat(w * steep, 16) * cell) & (k > 0) & (k < 12))         # well within it, not at its rim
    i = i[(y[i, 0] > 0) & (y[i, -1] > 0)]
    if not len(i):
        return None
    q, of, out = q[i, k[i]], i // 16, u[i // 16]
    a = ask("rays", path=npz(o=np.float32(q + .96 * cell * out), d=np.float32(-out)), on=[o], far=float(1.92 * cell))["arrays"]
    none = (a["body"].reshape(-1) < 0) | (np.einsum("ij,ij->i", a["n"], out) <= 0)
    off = np.abs(says(q + (.96 * cell - np.where(none, 0, a["t"].reshape(-1)))[:, None] * out)) > .2 * np.repeat(steep, 16)[i] * cell       # what it meets is a shard
    i = np.flatnonzero(none | off)
    # A blade's edge, flakes of rust: here and there one is torn, and that is an edge. Of a wall it is a good part of all that is thin.
    if len(i) < max(40, .02 * len(q)) or len(np.unique(of[i])) < .22 * len(u) or len(np.unique(np.floor(q[i] / cell), axis=0)) < 20:
        return None
    mid = q[i[((q[i] - np.median(q[i], 0)) ** 2).sum(1).argmin()]]
    return mid, float(np.median(w[of[i]])) * cell, len(i) / len(q)


def _slit(says, o, cell):
    """A gap in f that is narrower than a cell and so comes out as a row of pits with skin between: (where it is worst, from, to, how wide, metres), or None. Asked of f where the skin is whole
    beside a pit: solid to both sides under it and air between them, two cells deep, and open air over it, which the bottom of a crease between two bodies has not."""
    v, f = o.v, o.f
    if len(f) < 100:
        return None
    n = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-30)
    way = np.stack([np.bincount(f.ravel(), np.repeat(n[:, k], 3), len(v)) for k in range(3)], 1)
    way /= np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-30)
    near = np.zeros(len(v), bool)
    near[f[(np.einsum("ij,ikj->ik", n, way[f]) < .75).any(1)]] = True
    for _ in range(5):
        near[f[near[f].any(1)]] = True
    at = np.flatnonzero(near & (np.linalg.norm(way, axis=1) > .5))        # not where all its faces are nothing
    dice = np.random.default_rng(1)
    if len(at) > (most := min(6000, 600 + len(v) // 20)):
        at = np.sort(dice.choice(at, most, replace=False))
    if not len(at):
        return None
    p, up = v[at], way[at]
    side = np.cross(up, np.eye(3)[np.abs(up).argmin(1)])
    side /= np.linalg.norm(side, axis=1, keepdims=True)
    other = np.cross(up, side)
    ways = np.stack([side, other, (side + other) * .5 ** .5, (side - other) * .5 ** .5], 1)
    steps = np.linspace(-1.2, 1.2, 17)

    def across(i, j, deep):         # f under the skin from one side to the other, for each of i along its way j
        q = (p[i] - up[i] * deep * cell)[:, None] + ways[i, j][:, None] * (steps * cell)[:, None]
        return says(q.reshape(-1, 3)).reshape(len(i), -1)

    def between(x):                 # how much of it is air with solid to both sides
        air = x > 0
        return np.where(air[:, 0] | air[:, -1], 0, air.sum(1)) * (steps[1] - steps[0])
    i, j = (x.ravel() for x in np.indices((len(p), 4)))
    wide = np.full(len(i), 9.)
    for deep in (1., 2., .5):
        is_ = between(across(i, j, deep))
        on = (is_ > 0) & (is_ < 1)
        i, j, wide = i[on], j[on], np.minimum(wide[on], is_[on])
        if not len(i):
            return None
    over = (p[i] + up[i] * .7 * cell)[:, None] + ways[i, j][:, None] * (np.array([-1.2, 0, 1.2]) * cell)[:, None]
    on = (says(over.reshape(-1, 3)).reshape(-1, 3) > 0).all(1)
    i, wide = i[on], wide[on]
    if not len(i):
        return None
    k = np.unique(i)
    wide = np.array([wide[i == a].min() for a in k]) if len(k) < 2000 else np.full(len(k), np.median(wide))
    # Of one gap: what lies within six cells of another. A few by themselves are a grain, not a gap.
    q, left, best = p[k], np.ones(len(k), bool), None
    while left.any():
        mine = np.zeros(len(k), bool)
        new = [int(np.flatnonzero(left)[0])]
        while len(new):
            mine[new] = True
            new = np.flatnonzero(left & ~mine & (((q[:, None] - q[new][None]) ** 2).sum(2).min(1) < (6 * cell) ** 2))
        left &= ~mine
        g = q[mine]
        a = g[((g - g[0]) ** 2).sum(1).argmax()]
        b = g[((g - a) ** 2).sum(1).argmax()]
        long_ = np.linalg.norm(a - b)
        if mine.sum() >= 6 and long_ > 8 * cell and (best is None or long_ > best[0]):
            best = long_, g[((g - (a + b) / 2) ** 2).sum(1).argmin()], a, b, float(np.median(wide[mine])) * cell
    return best and best[1:]


def surface(f, lo, hi, cell, mat="Body", loose=2, fit=2, crumbs=0, again=None, only=None):
    """The skin of a field of your own, closed: f takes (n, 3) metres and gives n numbers, below 0 inside, about how far the skin is. cell: metres, how fine.
    Where it goes out of lo..hi it is cut flat, and said if that box is only a little too small. crumbs=.005: loose pieces no larger than that go, as noise leaves them. Where f grows faster than metres do more is looked at by itself; loose: more if small pieces are missing all the same; fit: how often each point is moved onto the skin, 0 for not at all. A sharp edge of f is sharp here, a blade's too, where it is thinner than a cell.
    again=m: m is what it gave of this lo, hi and cell, and f was changed since in a small place: only that is made anew, and joined as all of it would be. only=(lo, hi): where; else
    it is found, but for a new loose piece. o.was: which point of m each point is, -1 for a new one."""
    global _cell
    if np.ndim(lo) == 0 or np.ndim(hi) == 0 or np.ndim(cell):
        raise Wrong("surface takes the field, two corners of a box and then how wide a cell is", "ra.surface(f, (-.1, -.1, 0), (.1, .1, .3), .002)")
    before, _cell = _cell, float(cell)
    try:
        return _surface(f, lo, hi, cell, mat, loose, fit, crumbs, again, only)
    finally:
        _cell = before


def _surface(f, lo, hi, cell, mat, loose, fit, crumbs, again, only):
    lo, hi = _f64(lo), _f64(hi)
    n = np.maximum(np.ceil((hi - lo) / cell).astype(np.int64), 1)
    if not (cell > 0 and (hi > lo).all()):
        raise Wrong("surface: lo is less than hi each way, and cell more than 0, metres")

    ends = lo + .5 * cell, lo + (n - .5) * cell
    says, at = _asks("surface", f, *ends)
    # Said before the long work. A form that goes on is cut there on purpose, or nobody would have put the wall there; one that ends right behind it was to be whole.
    note, fits, over, meant, short = {}, [lo.copy(), hi.copy()], [], [], []
    for k in range(3):
        for side in (0, 1):
            def inside(cells, also=np.zeros((0, 3)), k=k, side=side):
                u = [np.linspace(ends[0][i] - max(cells, 0) * cell, ends[1][i] + max(cells, 0) * cell, int(min(max(n[i], 2), 40))) for i in range(3)]
                u[k] = ends[side][k:k + 1] + (2 * side - 1) * cells * cell
                p = np.stack(np.meshgrid(*u, indexing="ij"), -1).reshape(-1, 3)
                also = also.copy()
                also[:, k] = u[k][0]        # a thin limb goes through between the others
                p = np.concatenate([p, also])
                return p[says(p) < 0]
            p = inside(0)
            if not len(p):
                continue
            try:
                with np.errstate(all="ignore"):
                    far = next((d for d in (.5, 1, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64) if d <= max(3, .2 * n[k]) and not len(inside(d, p))), None)
                if far is None or far > max(3, .02 * n[k]) and len(inside(-far)) < 2 * len(p):
                    meant.append((k, ends[side][k]))
                    continue
            except Exception:       # an f that knows nothing outside of the box
                continue
            short.append((k, side, far, p))
    places_ = lambda k=None, side=0, n=9: np.stack(np.meshgrid(*[np.linspace(a, b, n) if i != k else [ends[side][k]] for i, (a, b) in enumerate(zip(*ends))], indexing="ij"), -1).reshape(-1, 3)      # noqa: E731
    if len(meant) == 6 and all((says(places_(k, side)) < 0).all() for k in range(3) for side in (0, 1)) and (says(places_(n=24)) > 0).any():
        note["turned"] = f"surface: f is below 0, inside, all round the sides of lo..hi, {lo.round(4).tolist()} to {hi.round(4).tolist()}: what comes is a block with a hollow in it. Fix: -f, if the hollow was to be the thing"
        _shown({"wrong": [note["turned"]]})
    elif len(meant) == 6 and all((says(places_(k, side)) < 0).all() for k in range(3) for side in (0, 1)):
        note["turned"] = f"surface: f is below 0, inside, at every place of lo..hi, {lo.round(4).tolist()} to {hi.round(4).tolist()}: what comes is that box itself. Fix: f above 0 outside the thing, in metres from its skin; or a larger lo..hi"
        _shown({"wrong": [note["turned"]]})
    for k, side, far, p in short:
        # A sliver beside an end that is cut open on purpose, as where a skirt flares or two legs meet: that end is trimmed after, and it goes with it.
        if far <= 2 and any(j != k and np.abs(p[:, j] - at_).min() < 3 * cell for j, at_ in meant):
            continue
        fits[side][k] = ends[side][k] + (2 * side - 1) * (far + 1) * cell
        over.append(f"{'xyz'[k]} = {ends[side][k]:.4g} round {p.mean(0).round(4).tolist()}")
    if over:
        note["cut"] = [f"surface: lo..hi is a little too small: the skin is cut flat at {', '.join(over)}, and ends right behind that. Fix: " + ", ".join(f"{a} = ({', '.join(f'{x:.4g}' for x in b)})" for a, b, c in zip(("lo", "hi"), fits, (lo, hi)) if (b != c).any())]
        _shown({"wrong": note["cut"]})
    # A fold of a lid or lip on fewer than two cells comes out as a row of notches.
    todo, small, drawn, grown = [f], [], [], []
    while todo:
        g = todo.pop()
        drawn += [g] if isinstance(g, carve) else []
        if isinstance(g, _Risen):
            _fits("risen: high", g.high, np.stack([lo, hi]), "lo to hi")
            grown.append(g)
        small += [x for x in getattr(g, "fine", ()) if x[0] < 2 * cell and x[1] > .15 * cell] if isinstance(g, opening) else []
        todo += [x for x in (getattr(g, k, None) for k in "fab") if callable(x)] if isinstance(g, (opening, carve, _Melted, _Risen)) else []
    if small:
        w, _, name = min(small)
        note["ragged"] = f"surface: a fold of the opening's {name}= is {w * 1e3:.2g} mm wide, and a cell is {cell * 1e3:.2g}: its edge comes out ragged. Fix: cell={w / 2.5:.2g}, and fewer() after, or a wider fold"
        _shown({"wrong": [note["ragged"]]})
    if again is None and only is not None:
        raise Wrong("surface: only= is where f was changed, and again= the mesh of before", "again=m, only=(lo, hi)")
    wrong = []
    if again is not None:
        o, hole, note["again"] = _patched(at, lo, n, cell, mat, loose, fit, crumbs, again, only)
        steep = None
    else:
        global _cuts
        before, _cuts = _cuts, {"of": {}, "cell": cell}
        try:
            o, hole, steep = _skinned(at, lo, n, cell, mat, loose, fit)
            _missed(float(np.linalg.norm(np.ptp(o.v, axis=0))) if len(o.v) else 0., cell)
        finally:
            _cuts = before
        if crumbs:
            o = _swept(o, crumbs)
    if steep:
        note["steep"] = "surface: f grows {0:.2g} times as fast as metres do at {1}, and {2:.1f} million places more were asked where it is steep. Fix: divide what is steep there by {0:.2g}".format(*steep)
        _shown({"wrong": [note["steep"]]})
    if again is None and (slit := _slit(says, o, cell)):
        a, b, c = (x.round(4).tolist() for x in slit[:3])
        wrong.append(f"surface: a gap about {slit[3] * 1e3:.2g} mm wide, from {b} over {a} to {c}, is narrower than a cell ({cell * 1e3:.3g} mm): it comes out as a row of pits. Fix: "
                     f"{cell * 1.2e3:.2g} mm and more, or shut and a line painted or dented in, or a cell under its width")
    if again is None and (gone := _lost(says, o, cell)):
        wrong.append(f"surface: a wall about {gone[1] * 1e3:.2g} mm thick comes out torn, as at {gone[0].round(4).tolist()}: a cell of {cell * 1e3:.3g} mm is too wide for it. Fix: "
                     + (f"cell={gone[1] / 1.8:.2g}, and fewer() after, or " if gone[1] > .5 * cell else "") + f"a wall of {cell * 1.8e3:.2g} mm")
    for g in grown if again is None and len(o.v) else ():
        # What grows is whole in the box, and the skin comes nowhere near it. Where it goes out of the box its root may lie in another piece.
        p = places_(n=32)
        near = _f64(g.g(p)) < np.max(hi - lo) / 31
        edge = ((p == ends[0]) | (p == ends[1])).any(1)
        if near.any() and not (near & edge).any() and (off := _f64(g.g(o.v))).min() > max(g.at[-1], 2 * cell):
            i = off.argmin()
            wrong.append(f"risen: what is to grow out of the skin stays {off[i]:.3g} m off it, nearest at {o.v[i].round(4).tolist()}, so nothing rises. Fix: its root in the skin there")
    if hole is not None:
        where, edges, off, worst = hole
        wrong.append(f"surface: it is open at {where}, along {edges} edges: asked twice for one place, beside other places each time, f gives two numbers"
                     + (f", up to {off * 1e3:.2g} mm apart, at {worst}" if off else "") + ". Fix: an f of the place alone, not of what else is asked with it (its min(), its mean(), len(p))")
    o.told = {**note, **(_shown({"wrong": wrong}) if wrong else {})}
    for g in drawn if len(o.f) and again is None else ():
        g.high(o.v)
    return o


def tress(line, wide, thick=None, up=None, lines=10):
    """The lines round one tress, tail or strand of a plait, for strands(sheets=[..]): line (points, 3) its middle, root first; wide, thick (six tenths of that): metres across, one or one a
    point, small where it ends; up: the way its broad side looks, (3,) or one a point. (lines, points, 3), the last on the first."""
    p = np.asarray(line, np.float64)
    if p.ndim != 2 or p.shape[1] != 3 or len(p) < 2:
        raise Wrong(f"tress: line is {p.shape}, and it is (points, 3), its middle from the root on")
    wide = np.broadcast_to(np.asarray(wide, np.float64), len(p))
    thick = .6 * wide if thick is None else np.broadcast_to(np.asarray(thick, np.float64), len(p))
    on = np.gradient(p, axis=0)
    on /= np.maximum(np.linalg.norm(on, axis=1, keepdims=True), 1e-12)
    if up is None:
        # Carried along the line, so that it is nowhere wrung.
        out = [np.eye(3)[np.argmin(np.abs(on[0]))]]
        for t in on:
            q = out[-1] - t * (out[-1] @ t)
            out.append(q / max(np.linalg.norm(q), 1e-12))
        out = np.array(out[1:])
    else:
        out = np.broadcast_to(np.asarray(up, np.float64), p.shape)
        out = out - on * (out * on).sum(1, keepdims=True)
        out = out / np.maximum(np.linalg.norm(out, axis=1, keepdims=True), 1e-12)
    side = np.cross(on, out)
    a = np.linspace(0, 2 * np.pi, lines + 1)[:, None, None]
    o = p + np.cos(a) * side * wide[:, None] / 2 + np.sin(a) * out * thick[:, None] / 2
    o[-1] = o[0]
    return o


def _camera(camera):
    """Where a photo was taken from, as view.json has it in a file's metres (Y up, the front to +Z), in this module's: place, right, up, away, and half of what is seen across at 1 m."""
    try:
        if isinstance(camera, (str, os.PathLike)):
            with open(_real(os.fspath(camera))) as o:
                camera = json.load(o)
        at, to = (_f64(camera[k])[[0, 2, 1]] * [1, -1, 1] for k in ("from", "to"))
        lens, roll = float(camera.get("lens", 50)), np.radians(float(camera.get("roll", 0)))
        away = (to - at) / np.linalg.norm(to - at)
        if not (np.isfinite(away).all() and lens > 0 and np.isfinite(roll)):
            raise ValueError
    except (OSError, ValueError, TypeError, KeyError, IndexError, AttributeError, FloatingPointError):
        raise Wrong("camera is a .json file or what stands in one", '{"from": [x, y, z], "to": [x, y, z], "lens": 85, "roll": 0}, in the metres of a .glb: Y up, the front to +Z') from None
    right = np.cross(away, [0, 0, 1])
    right = right / np.linalg.norm(right) if np.linalg.norm(right) > 1e-6 else np.array([1., 0, 0])
    up = np.cross(right, away)
    c, s = np.cos(roll), np.sin(roll)
    return at, right * c + up * s, up * c - right * s, away, 18 / lens


def seen(f, lo, hi, view="front", size=700, photo=None, piece=None, turn=0, camera=None):
    """Your field itself, before any skin of it: (h, w, 3) uint8, clay in a low light from the left, in a second or two. f, lo, hi as in surface(); view: "front" "side" "back"
    "top" "3/4" or [turn, tilt]; size: pixels of its longer side. photo="photo/1.jpg", piece=[left, top, right, bottom]: that part of it beside, as high, in shares or pixels
    of the photo once it is turned by `turn` degrees, anticlockwise. camera="view.json", or what stands in it: from where the photo was taken, so that one lies on the other and
    the field's outline is drawn on the photo; with no piece, the part of it where lo to hi lies. The picture is also in .relay-art/look/seen.png."""
    lo, hi = _f64(lo), _f64(hi)
    if not (hi > lo).all():
        raise Wrong("seen: lo is less than hi each way, metres")
    names = {"front": (0, 0), "side": (90, 0), "back": (180, 0), "top": (0, 90), "above": (0, 90), "3/4": (35, 20)}
    if isinstance(view, str) and view not in names:
        raise Wrong(f"seen: view is {', '.join(names)} or [turn, tilt], not {view!r}")
    says, at = _asks("seen", f, lo, hi)
    if photo is not None:
        bare = picture(photo)
        photo = bare[..., :3]
    if camera is None:
        a, b = np.radians(names[view] if isinstance(view, str) else view)
        right = np.array([np.cos(a), np.sin(a), 0])
        away = np.array([-np.sin(a) * np.cos(b), np.cos(a) * np.cos(b), -np.sin(b)])
        up = np.cross(right, away)
        middle, half = (lo + hi) / 2, [np.abs(x) @ (hi - lo) / 2 for x in (right, up, away)]
        px = round_ = 2 * max(half[0], half[1]) / size
        w, h = (max(int(np.ceil(2 * x / px)), 1) for x in half[:2])
        start = middle - away * half[2]

        def rays(x, y):
            return start + np.multiply.outer((x + .5 - w / 2) * px, right) + np.multiply.outer((h / 2 - y - .5) * px, up), away
    else:
        start, right, up, away, lens = _camera(camera)
        tall, broad = photo.shape[:2] if photo is not None else (1000, 1000)
        cos, sin = np.cos(np.radians(turn)), np.sin(np.radians(turn))
        whole = np.array([abs(cos) * broad + abs(sin) * tall, abs(sin) * broad + abs(cos) * tall])
        p = np.array([[(lo, hi)[k >> i & 1][i] for i in range(3)] for k in range(8)]) - start
        deep = p @ away
        if not (deep > 0).any():
            raise Wrong("seen: what is between lo and hi is behind the camera", "the camera's places are in the metres of a .glb: Y up, the front to +Z")
        whole_ = piece is None
        if piece is None:
            piece = np.r_[0, 0, whole]
            if (deep > 1e-6).all():
                i, j = (p @ q / deep / lens * broad / 2 for q in (right, -up))
                q = np.stack([i * cos + j * sin, j * cos - i * sin], 1) + whole / 2
                a, b = q.min(0), q.max(0)
                a, b = a - .06 * (b - a).max(), b + .06 * (b - a).max()
                if photo is not None:
                    a, b = np.maximum(a, 0), np.minimum(b, whole)
                if not (b - a > 1).all():
                    raise Wrong("seen: what is between lo and hi is not on the photo by this camera", "its places are in the metres of a .glb: Y up, the front to +Z")
                piece = np.r_[a, b]
        elif np.max(piece) <= 1.001:
            piece = _f64(piece) * np.r_[whole, whole]
        part = _f64(piece)
        if part.shape != (4,) or not (part[2:] > part[:2]).all():
            raise Wrong(f"piece is {piece}", "[left, top, right, bottom], in shares of the photo (0 to 1) or in its pixels")
        h = max(int(round(size * min((part[3] - part[1]) / (part[2] - part[0]), 1))), 1)
        one = (part[3] - part[1]) / h
        w = max(int(round((part[2] - part[0]) / one)), 1)
        # Of a pixel, at the middle of the box; and where the box ends, for what a bundle of rays has round it.
        px, round_ = (max(x, 1e-9) * lens * 2 / broad * one for x in (np.mean(deep), np.linalg.norm(p, axis=1).max()))

        def rays(x, y):
            u, v = part[0] - whole[0] / 2 + (x + .5) * one, part[1] - whole[1] / 2 + (y + .5) * one
            d = away + np.multiply.outer((u * cos - v * sin) * 2 * lens / broad, right) - np.multiply.outer((u * sin + v * cos) * 2 * lens / broad, up)
            return start, d / np.linalg.norm(d, axis=-1, keepdims=True)

    def place(x, y, t):
        p, d = rays(x, y)
        return p + (np.multiply.outer(t, d) if d.ndim == 1 else t[:, None] * d)

    def grows(p):
        """How fast f changes about each place."""
        y, e = says(p), np.eye(3) * px
        return np.linalg.norm([np.maximum(np.abs(says(p + x) - y), np.abs(says(p - x) - y)) for x in e], axis=0) / px

    def through(x, y, wide):
        """Where rays come into the box, `wide` larger, and where they leave it."""
        p, d = rays(x, y)
        d = np.where(np.abs(d) < 1e-9, 1e-9, d)
        a, b = (lo - wide - p) / d, (hi + wide - p) / d
        return np.maximum(np.minimum(a, b).max(1), 0), np.maximum(a, b).min(1)

    def on_its_way(x, y, t, end, fast, wide, turns):
        """Each ray as far as nothing can be within `wide` of it; where f fell faster than was thought, back a step and slower. Where it is then, where it was before, and f at both."""
        t0, y0, t1, y1 = (np.full(len(t), np.nan) for _ in range(4))
        slow = fast.copy()
        go, now, was, had = np.arange(len(t)), t.copy(), t.copy(), np.full(len(t), np.nan)
        for _ in range(turns):
            d = says(place(x[go], y[go], now))
            rate = np.nan_to_num(np.abs(d - had) / np.maximum(now - was, 1e-30))
            back = (rate > 1.2 * slow[go]) & (d > 0) & (now - was > .2 * px)
            slow[go] = np.where(back, rate, np.maximum(slow[go] / 2, fast[go]))
            now, d = np.where(back, was, now), np.where(back, had, d)
            t1[go], y1[go] = now, d
            t0[go], y0[go] = np.where(back, np.nan, was), np.where(back, np.nan, had)
            step = d / slow[go] - wide
            on = (d / fast[go] - wide > max(.3 * wide, .02 * px)) & (now < end[go])
            go, was, had = go[on], now[on], d[on]
            now = was + np.maximum(step[on], .1 * px)
            if not len(go):
                break
        return t1, y1, t0, y0
    p = lo + (hi - lo) * np.random.default_rng(1).random((1000, 3))
    fast = grows(p)
    if (fast == 0).mean() > .2:
        _shown({"wrong": [f"seen: f is the same number all round {p[(fast == 0).argmax()].round(4).tolist()} and over much of the box, so rays go past what is there. Fix: an f that says about how far the skin is, everywhere"]})
    # Bundles of rays go as far as none of them can have met it, then the smaller ones they are made of from there.
    k = 64
    x, y = (q.reshape(-1) for q in np.meshgrid(np.arange(0, w, k), np.arange(0, h, k)))
    t, fast = np.zeros(len(x)), np.full(len(x), max(np.quantile(fast, .95), 1e-9))
    while k > 1:
        i, j, wide = x + k / 2 - .5, y + k / 2 - .5, k * round_ * .75
        t0, end = through(i, j, wide)
        on = np.maximum(t, t0) < end
        i, j, x, y, t, end, fast = i[on], j[on], x[on], y[on], np.maximum(t, t0)[on], end[on], fast[on]
        for _ in range(4):      # and on, where f is not as steep there as it was on the way
            t = on_its_way(i, j, t, end, fast, wide, 24)[0]
            on = t < end
            i, j, x, y, t, end, was = i[on], j[on], x[on], y[on], t[on], end[on], fast[on]
            fast = grows(place(i, j, t))
            if len(t):
                fast = np.clip(fast, max(np.median(fast), 1e-9), max(8 * np.median(fast), 1e-9))
            if (fast > .7 * was).all():
                break
        k //= 4
        fast = np.repeat(fast, 16)
        i, j = np.tile(np.arange(4) * k, 4), np.repeat(np.arange(4) * k, 4)
        x, y, t = (x[:, None] + i).reshape(-1), (y[:, None] + j).reshape(-1), np.repeat(t, 16)
        on = (x < w) & (y < h)
        x, y, t, fast = x[on], y[on], t[on], fast[on]
    # Each ray by itself, until it is through; where between its last two places is told by f at both.
    deep = np.full((h, w), np.nan)
    t0, end = through(x, y, 0)
    on = np.maximum(t, t0) < end
    x, y, t, end, fast = x[on], y[on], np.maximum(t, t0)[on], end[on], fast[on]
    t, d, was, had = on_its_way(x, y, t, end, fast, 0, 100)
    t = np.where((d < 0) & (had > 0), was + (t - was) * had / np.maximum(had - d, 1e-30), t)
    on = (t < end) & (d < .5 * px * fast)
    deep[y[on], x[on]] = t[on]
    y, x = np.nonzero(~np.isnan(deep))
    if not len(x):
        raise Wrong("seen: no ray meets anything between lo and hi", "f is below 0 inside, places in metres, Z up, the front to -Y")
    out = np.full((h, w), .02)
    p = place(x, y, deep[y, x])
    e = _f64([[1, 1, 1], [1, -1, -1], [-1, 1, -1], [-1, -1, 1]]) * px * .6
    g = np.stack([at(p + z) for z in e], -1) @ e
    g = g @ np.stack([right, up, -away], -1)
    g /= np.maximum(np.linalg.norm(g, axis=1, keepdims=True), 1e-30)
    out[y, x] = .03 + .75 * np.maximum(g @ [-.82, .44, .36], 0) + .09 * np.maximum(g[:, 2], 0)
    out = np.repeat((np.clip(out, 0, 1) ** .65 * 255 + .5).astype(np.uint8)[..., None], 3, 2)
    if photo is not None:
        photo = _piece(photo, piece, turn, h)
        if camera is not None:
            if whole_:
                met = np.full((h, w, 3), np.nan, np.float32)
                met[y, x] = p
                _offs(_job("outline", [dict(photo=bare, metre=np.nan_to_num(((met - start) @ away) * lens * 2 / broad * one), p=np.nan_to_num(met),
                                            lie=np.float32([[part[0], part[1], one, one, cos, sin, (broad - whole[0] * cos + whole[1] * sin) / 2, (tall - whole[0] * sin - whole[1] * cos) / 2]]))]))
            # Its outline on the photo, and where one form ends before another.
            far = np.where(np.isnan(deep), 1e9, deep)
            for k in (0, 1):
                a, b, c, d = (np.roll(far, -i, k) for i in (-1, 0, 1, 2))
                edge = np.abs(c - b) > 6 * px + 2 * np.minimum(np.abs(b - a), np.abs(d - c))
                edge[(slice(None),) * k + (slice(-1, None),)] = False
                on = edge[:, :photo.shape[1]]
                photo[on] = np.where((np.maximum(b, c) > 1e8)[:, :photo.shape[1]][on][:, None], [255, 40, 40], [255, 225, 60])
        out = np.concatenate([out, np.full((h, 6, 3), 255, np.uint8), photo], 1)
    os.makedirs(_real(".relay-art/look"), exist_ok=True)
    _png(_real(".relay-art/look/seen.png"), out)
    return out


def _piece(x, piece, turn, high):
    """A part of a picture that was turned anticlockwise by so many degrees, so many pixels high."""
    a = np.radians(turn)
    h, w = x.shape[:2]
    c, s = np.cos(a), np.sin(a)
    wide, tall = abs(c) * w + abs(s) * h, abs(s) * w + abs(c) * h
    q = _f64([0, 0, 1, 1] if piece is None else piece)
    if q.shape == (4,) and q.max() <= 1.001:
        q = q * [wide, tall, wide, tall]
    if q.shape != (4,) or not (q[2] > q[0] and q[3] > q[1]):
        raise Wrong(f"piece is {piece}", "[left, top, right, bottom], in shares of the photo (0 to 1) or in its pixels")
    one = (q[3] - q[1]) / high
    many = int(np.ceil(max(one, 1)))
    across = max(int(round((q[2] - q[0]) / one)), 1)
    u = q[0] - wide / 2 + (np.arange(across * many) + .5) * one / many
    v = (q[1] - tall / 2 + (np.arange(high * many) + .5) * one / many)[:, None]
    i, j = u * c - v * s + w / 2 - .5, u * s + v * c + h / 2 - .5
    in_ = (i > -1) & (i < w) & (j > -1) & (j < h)
    i, j = np.clip(i, 0, w - 1), np.clip(j, 0, h - 1)
    i0, j0 = np.minimum(i.astype(int), max(w - 2, 0)), np.minimum(j.astype(int), max(h - 2, 0))
    i1, j1 = np.minimum(i0 + 1, w - 1), np.minimum(j0 + 1, h - 1)
    di, dj = (i - i0)[..., None], (j - j0)[..., None]
    o = ((x[j0, i0] * (1 - di) + x[j0, i1] * di) * (1 - dj) + (x[j1, i0] * (1 - di) + x[j1, i1] * di) * dj) * in_[..., None]
    return (o.reshape(high, many, across, many, 3).mean((1, 3)) + .5).astype(np.uint8)


def _png(path, x):
    def part(name, b):
        return struct.pack(">I", len(b)) + name + b + struct.pack(">I", zlib.crc32(name + b))
    h, w = x.shape[:2]
    with open(path, "wb") as o:
        o.write(b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + part(b"IDAT", zlib.compress(np.concatenate([np.zeros((h, 1), np.uint8), x.reshape(h, -1)], 1).tobytes(), 1)) + part(b"IEND", b""))


def _hides(body, hidden, size=1024):
    """White where a triangle of the body is to be seen, and round it; black on the others. A texel both touch is white."""
    o = np.full((size, size), 255, np.uint8)
    uv = (np.asarray(body.uv, np.float64).reshape(-1, 3, 2) * [1, -1] + [0, 1]) % 1.0001 * size      # v goes up, and a picture's rows down
    for put, some in ((0, hidden), (255, ~hidden)):
        for a, b, c in uv[some]:
            lo, hi = np.maximum(np.floor(np.minimum(np.minimum(a, b), c)).astype(int) - (put == 0), 0), np.minimum(np.ceil(np.maximum(np.maximum(a, b), c)).astype(int) + (put == 0), size)
            w = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
            if (hi <= lo).any() or abs(w) < 1e-9 or (hi - lo).max() > size // 2:
                continue
            x, y = np.arange(lo[0], hi[0]) + .5, (np.arange(lo[1], hi[1]) + .5)[:, None]
            s, t = ((x - a[0]) * (c[1] - a[1]) - (y - a[1]) * (c[0] - a[0])) / w, ((b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0])) / w
            out = 1.5 / np.sqrt(abs(w)) if put == 0 else 0
            o[lo[1]:hi[1], lo[0]:hi[0]][(s >= -out) & (t >= -out) & (s + t <= 1 + out)] = put
    return o


def _swept(m, crumbs):
    """Without the pieces that are no larger than so many metres any way; the largest stays."""
    if not 0 < crumbs < np.inf:
        raise Wrong(f"surface: crumbs={crumbs!r}: how large a loose piece may be and still goes, metres", "crumbs=.005")
    f = m.f.astype(np.int64)
    no = _pieces(f, len(m.v))
    lo, hi = np.full((len(no), 3), np.inf), np.full((len(no), 3), -np.inf)
    np.minimum.at(lo, no, m.v)
    np.maximum.at(hi, no, m.v)
    long = np.where(hi < lo, 0, hi - lo).max(1)
    on = (long > crumbs) | (long == long.max())
    f = f[on[no[f[:, 0]]]]
    used, f = np.unique(f, return_inverse=True)
    o = Mesh(m.v[used], f.reshape(-1, 3), mat=m.mats[0])
    return o if m.was is None else o._was(m.was[used])


def _alike(a, b, near):
    """For each place of a which of b lies there, no further off than near, or -1."""
    h, low = 8 * near, np.minimum(a.min(0), b.min(0)) - 16 * near
    wide = np.floor((np.maximum(a.max(0), b.max(0)) - low) / h).astype(np.int64) + 3
    row = np.int64([1, wide[0], wide[0] * wide[1]])
    key = np.floor((b - low) / h).astype(np.int64) @ row
    s = np.argsort(key, kind="stable")
    key = key[s]
    best, which = np.full(len(a), np.inf), np.full(len(a), -1)
    for k in range(8):
        ask = np.floor((a - low + near * (_f64([k & 1, k >> 1 & 1, k >> 2]) * 2 - 1)) / h).astype(np.int64) @ row
        i, end = np.searchsorted(key, ask), np.searchsorted(key, ask, "right")
        while (on := np.nonzero(i < end)[0]).size:
            j = s[i[on]]
            d = np.abs(a[on] - b[j]).max(1)
            t = d < np.minimum(best[on], near)
            best[on[t]], which[on[t]] = d[t], j[t]
            i[on] += 1
    return which


def _patched(at, lo, n, cell, mat, loose, fit, crumbs, old, only):
    """What _skinned and _swept give of all of it, made only where f is another than it was when it gave `old`: the mesh, a place where it is open or None, and what was made."""
    v, f = _f64(old.v), np.asarray(old.f).astype(np.int64)
    many = (n + 3) // 4 + 1
    row, last = np.int64([1, many[0], many[0] * many[1]]), many - 1
    block = lambda p: np.clip(np.floor((p - lo) / (4 * cell)).astype(np.int64), 0, last)
    of = lambda key: np.stack([key % row[1], key // row[1] % many[1], key // row[2]], -1)

    def round_(key, far):
        """These blocks and those as near to them as that."""
        for k in range(3):
            b = of(key)
            b = np.concatenate([b + d * np.eye(3, dtype=np.int64)[k] for d in range(-far, far + 1)])
            key = np.unique(b[((b >= 0) & (b <= last)).all(1)] @ row)
        return key
    if (v < lo - cell).any() or (v > lo + (n + 1) * cell).any():
        raise Wrong("surface: again= reaches out of lo..hi, so it is no mesh of this lo, hi and cell", "all of it anew, without again=")
    if only is not None:
        a, b = (_f64(x) for x in only)
        if a.shape != (3,) or b.shape != (3,) or not (a < b).all():
            raise Wrong("surface: only= is (lo, hi), two corners of the box in which f was changed, metres")
        a, b = block(a), block(b)
        if np.prod(b - a + 1.) > 3e7:
            raise Wrong(f"surface: only= is {np.prod(b - a + 1.) * 64e-6:.0f} million cells", "a smaller box, or none: then it is found")
        new = np.stack(np.meshgrid(*(np.arange(x, y + 1) for x, y in zip(a, b)), indexing="ij"), -1).reshape(-1, 3) @ row

    def moved(v, wide):
        """Blocks, `wide` of them in one, where the old skin is not on the new one. In creases a point here and there never was: so it is where many are, or one by much."""
        t = _f64([[1, 1, 1], [1, -1, -1], [-1, 1, -1], [-1, -1, 1]]) * cell * .2
        y = np.abs(at(v))
        some = np.nonzero(y > .02 * cell)[0]
        grows = np.linalg.norm(_beside(at, v[some], t) @ t, axis=1) / (4 * (cell * .2) ** 2)
        off = np.zeros(len(v))
        off[some] = y[some] / (cell * np.maximum(grows, 1e-9))
        key, k, n = np.unique(block(v) // wide @ row, return_inverse=True, return_counts=True)
        many = np.bincount(k, off > .1)
        on = (many >= 3) & (many > .2 * n)
        return np.unique(block(v[(on[k] & (off > .1)) | ((off > .5) & (wide == 1))]) @ row)
    # Where a box is named, a few places say whether that was all.
    if only is None or len(np.setdiff1d(moved(v[::16], 4), round_(new, 1))):
        new = np.union1d([] if only is None else new, moved(v, 1)).astype(np.int64)
    home = block(v[np.sort(f, 1)].sum(1) / 3) @ row
    stand = np.unique(block(v) @ row)
    if not len(new):
        return Mesh(v, f, mat=mat, _sure=True)._was(np.arange(len(v))), None, "nothing: f is as it was on all of its skin"
    for go in range(12):
        mine, asked = round_(new, 1), round_(new, 5)
        if len(np.intersect1d(asked, stand)) > .6 * len(stand):
            break
        o, _, _ = _skinned(at, lo, n, cell, mat, loose, fit, (asked, np.intersect1d(asked, stand)))
        w, g = o.v, o.f.astype(np.int64)
        near = np.nonzero(np.isin(block(v) @ row, asked))[0]
        to = np.full(len(w), -1)
        if len(near) and len(w):
            to = _alike(w, v[near], .02 * cell)
            to = np.where(to >= 0, near[to], -1)
        # Round what is made anew the two are the same. Where they are not f was changed there as well.
        sure = np.setdiff1d(round_(new, 3), mine)
        met = np.zeros(len(v), bool)
        met[to[to >= 0]] = True
        ring = near[np.isin(block(v[near]) @ row, sure)]
        lost = ring[~met[ring]]
        if go == 0 and len(ring) > 50 and len(lost) > .5 * len(ring):
            raise Wrong("surface: again= is not what surface() gave of this lo, hi and cell, or f was changed all round only= as well", "all of it anew, without again=")
        odd = [block(v[lost]) @ row]
        if not crumbs and len(w):
            at_ = block(w) @ row
            odd.append(at_[(to < 0) & np.isin(at_, sure)])
        more = np.setdiff1d(np.concatenate(odd), new)
        if len(more):
            new = np.union1d(new, more)
            continue
        # By the middle of each face, worked out of the same numbers for both.
        p, name = np.where((to >= 0)[:, None], v[to], w), np.where(to >= 0, to, len(v) + np.arange(len(w)))
        q = np.take_along_axis(g, np.argsort(name[g], 1), 1)
        g = g[np.isin(block(p[q].sum(1) / 3) @ row, mine)]
        stay = f[~np.isin(home, mine)]
        used, k = np.unique(np.concatenate([stay, name[g]]), return_inverse=True)
        k = k.reshape(-1, 3)
        p = np.concatenate([v, w])
        on = np.unique(name[g])
        by = np.argsort(name)
        p[on] = w[by[np.searchsorted(name, on, sorter=by)]]        # where f is a hair's breadth another they go along
        m = Mesh(p[used], k, mat=mat, _sure=True)
        m._was(np.where(used < len(v), used, -1))
        if crumbs:
            m = _swept(m, crumbs)
        edge = np.sort(m.f[:, [0, 1, 1, 2, 2, 0]].reshape(-1, 2), 1)
        _, i, k = np.unique(edge @ np.int64([len(m.v), 1]), return_index=True, return_counts=True)
        open_ = m.v[edge[i[k == 1], 0]]
        if not len(open_):
            return m, None, f"{len(g)} of {len(m.f)} triangles, from {(lo + of(mine).min(0) * 4 * cell).round(4).tolist()} to {(lo + (of(mine).max(0) + 1) * 4 * cell).round(4).tolist()}"
        more = np.setdiff1d(block(open_) @ row, new)
        if not len(more):
            break
        new = np.union1d(new, more)
    # So much of it is another that all of it is no more work.
    o, hole, _ = _skinned(at, lo, n, cell, mat, loose, fit)
    o = _swept(o, crumbs) if crumbs else o
    return o._was(_alike(o.v, v, .02 * cell)), hole, "all of it: f was changed nearly everywhere, or again= was changed since"


def _beside(at, p, t):
    """f at each of p moved by each of t, (n, len(t)): of few in one asking, for an f may take its time however few they are."""
    if len(p) * len(t) > 1 << 19:
        return np.stack([at(p + z) for z in t], -1)
    return at((p[:, None] + t).reshape(-1, 3)).reshape(len(p), len(t))


def _left():
    """Bytes of memory still to be had, by the machine and by the limits this runs under."""
    def number(path, name=""):
        try:
            with open(path) as f:
                return next((int(x[len(name):].split()[0]) for x in f if x.startswith(name) and x[len(name):].split()[0].isdigit()), None)
        except (OSError, IndexError):
            return None
    kb = number("/proc/meminfo", "MemAvailable:")
    left = np.inf if kb is None else 1024. * kb
    try:
        with open("/proc/self/cgroup") as f:
            at = next((x[3:].strip() for x in f if x.startswith("0::/")), "")
    except OSError:
        at = ""
    while len(at) > 1:
        most, now = number(f"/sys/fs/cgroup{at}/memory.max"), number(f"/sys/fs/cgroup{at}/memory.current")
        if most is not None and now is not None:
            left = min(left, most - max(now - (number(f"/sys/fs/cgroup{at}/memory.stat", "file ") or 0), 0))
        at = at[:at.rindex("/")]
    return left


def _skinned(at, lo, n, cell, mat, loose, fit, only=None):
    """The skin of a field that is above 0 all round; a place where it is open, or None; and where f is steep, if that cost something: (times, place, asked more), or None."""
    part = (n + 3) // 4 + 1
    part = np.int64([1, part[0], part[0] * part[1], part[1]])
    # Coarse blocks first, and finer ones only where the skin may be: told by how far f says it is, and by how fast f changes from one block to the next.
    size = 64
    while size > 4 and size > n.max():
        size //= 4
    while np.ceil(n / size).prod() > 2e7:
        size *= 4
    b = np.stack(np.meshgrid(*(np.arange(0, k, size) for k in n), indexing="ij"), -1)[None]
    while True:
        there = (b < n).all(-1)
        y = np.full(there.shape, np.nan)
        middle = lo + (b[there] + size / 2) * cell
        y[there] = at(middle)
        fast = np.zeros(y.shape)
        for k in (1, 2, 3):
            d = np.nan_to_num(np.abs(np.diff(y, axis=k)))
            for i in (slice(1, None), slice(None, -1)):
                j = (slice(None),) * k + (i,)
                fast[j] = np.maximum(fast[j], d)
        far, fast = np.abs(y[there]), fast[there] / (size * cell)
        if size > 4:        # few, and far between: how steep it is at each is asked too
            fast = np.maximum(fast, np.linalg.norm(_beside(at, middle, np.eye(3) * .5 * cell) - y[there][:, None], axis=1) / (.5 * cell))
        on = far < np.maximum(loose, 1.5 * fast) * size * cell * .87
        if size >= 16 and not only:         # said before it fills the memory: what lies within half a block of the skin is its area, by larger blocks only about
            many = 2.3 * size ** 2 * float((far < size / 2 * cell * fast).sum())
            if many > 2e6 and 650 * many > (left := _left()) * (1 if size == 16 else 4):
                raise Wrong(f"surface: with a cell of {cell * 1e3:.2g} mm this has about {many / 1e6:.0f} million triangles and takes {.65e-6 * many:.0f} GB, and {left / 1e9:.1f} are free", f"cell={cell * (650 * many / (.6 * left)) ** .5:.2g}; what is finer is for bake(), or carve() and dented()")
        if only:            # blocks of four cells, by number: these, and what they lie in
            up = np.stack([only[0] % part[1], only[0] // part[1] % part[3], only[0] // part[2]], -1) * 4 // size
            on &= np.isin(b[there] // size @ part[:3], np.unique(up @ part[:3]))
        b = b[there][on]
        if size == 4:
            break
        size //= 4
        b = b[:, None, None, None] + size * np.stack(np.meshgrid(*[np.arange(4)] * 3, indexing="ij"), -1)
    wide, fast, whole = far[on] >= loose * size * cell * .87, fast[on], b     # wide: only the steepness kept these
    step = np.int64([1, n[0] + 2, (n[0] + 2) * (n[1] + 2)])
    grid = np.stack(np.meshgrid(*[np.arange(5)] * 3, indexing="ij"), -1).reshape(-1, 3)
    four = grid[(grid < 4).all(1)]
    eight = (four[:, None] + [[k & 1, k >> 1 & 1, k >> 2] for k in range(8)]) @ [25, 5, 1]
    side = [(k, s, sum(1 << i for i in range(8) if i >> k & 1 == s)) for k in range(3) for s in (0, 1)]
    many = (n + 3) // 4 + 1
    row = np.int64([1, many[0], many[0] * many[1]])
    if only:                # where the old skin is, the new one mostly is too
        b = np.union1d(b // 4 @ row, only[1])
        b = 4 * np.stack([b % row[1], b // row[1] % many[1], b // row[2]], -1)
        wide = np.zeros(len(b), bool)
    seen, bare, went = np.unique(b // 4 @ row), np.ones(len(b), bool), 0
    # Some blocks at a time, and of them only the cells the skin goes through are kept: a fine skin would not fit otherwise.
    # A corner that two lots ask lies, for one that all but touches the skin, in by the last digit of the one answer and out by that of the other: there the first answer holds.
    held, low, high, close = [], False, False, (np.zeros(0, np.int64), np.zeros(0))
    while len(b):
        beside = []
        for i in range(0, len(b), 1 << 14):
            u = b[i:i + (1 << 14)]
            keys, corner = np.unique((u @ step)[:, None] + grid @ step, return_inverse=True)
            corner = corner.reshape(-1, 125)
            x = at(lo + np.stack([keys % step[1], keys // step[1] % (n[1] + 2), keys // step[2]], -1) * cell)
            k = np.nonzero(np.abs(x) < .05 * cell)[0]
            if len(k):
                if len(close[0]):
                    j = np.minimum(np.searchsorted(close[0], keys[k]), len(close[0]) - 1)
                    known = close[0][j] == keys[k]
                    x[k[known]], k = close[1][j[known]], k[~known]
                j = np.searchsorted(close[0], keys[k])
                close = np.insert(close[0], j, keys[k]), np.insert(close[1], j, x[k])
            low, high = low or (x < 0).any(), high or (x >= 0).any()
            kind = ((x < 0)[corner][:, eight] << np.arange(8)).sum(-1)
            c = u[:, None] + four
            on = (kind > 0) & (kind < 255) & (c < n).all(-1)
            if not went:
                bare[i:i + (1 << 14)] = ~on.any(1)
            corner = corner[np.nonzero(on)[0][:, None], eight[np.nonzero(on)[1]]]
            c, kind = c[on], kind[on]
            held.append((c, keys[corner], x[corner], kind))
            # The skin goes on in the block beside, whatever f said of that from afar.
            for k, s, face in side:
                o = c[(c[:, k] % 4 == 3 * s) & (kind & face != 0) & (kind & face != face)]
                o[:, k] += 2 * s - 1
                beside.append(np.unique(o // 4 @ row))
        went += 1
        b = np.setdiff1d(np.concatenate(beside), seen)
        b = np.intersect1d(b, only[0]) if only else b
        seen = np.union1d(seen, b)
        b = 4 * np.stack([b % row[1], b // row[1] % many[1], b // row[2]], -1)
    vain, steep = np.nonzero(wide & bare)[0], None
    if len(vain) > max(40000, len(whole) / 3):
        i = vain[fast[vain].argmax()]
        steep = float(fast[i]), (lo + (whole[i] + 2) * cell).round(4).tolist(), 64e-6 * len(vain)
    if only and not sum(len(h[0]) for h in held):
        return Mesh(np.zeros((0, 3)), np.zeros((0, 3), np.int64), mat=mat, _sure=True), None, None
    if not sum(len(h[0]) for h in held):
        raise Wrong("surface: f is " + ("below 0" if low and not high else "above 0") + f" all over, at every place asked, {cell:.3g} m apart: nothing of its skin lies between lo and hi", "f is below 0 inside, in metres" + (f"; a cell under the thinnest of it, and it is {cell:.3g} m in a box of {float(np.max(n * cell)):.3g}" if n.min() < 12 else "; a larger loose"))
    c, keys, y, kind = (np.concatenate(h) for h in zip(*held))
    _, first, corner = np.unique(keys, return_index=True, return_inverse=True)
    corner, x = corner.reshape(-1, 8), y.reshape(-1)[first]
    i = np.unravel_index((differs := np.abs(y - x[corner])).argmax(), y.shape)
    differs = float(differs[i]), (lo + (c[i[0]] + [i[1] & 1, i[1] >> 1 & 1, i[1] >> 2]) * cell).round(4).tolist()
    del held, keys, y, first
    many, of = _patches()
    first = np.cumsum(many[kind]) - many[kind]
    v, w = np.zeros((int(many[kind].sum()), 3)), np.zeros(int(many[kind].sum()))
    each = []
    for i, (a, d, k) in enumerate(_EDGES):
        r = np.nonzero(of[kind, i] >= 0)[0]
        p, q = x[corner[r, a]], x[corner[r, d]]
        g = c[r] + _f64([a & 1, a >> 1 & 1, a >> 2])
        g[:, k] += p / (p - q)
        m = first[r] + of[kind[r], i]
        np.add.at(v, m, g)
        np.add.at(w, m, 1)
        each.append((corner[r, a] * 3 + k, m, np.full(len(r), i % 4), p < 0))
    v = lo + v / w[:, None] * cell
    # A quad round each edge that crosses: the four cells that have it, in turn.
    e, m, turn, inside = (np.concatenate(y) for y in zip(*each))
    s = np.lexsort((turn, e))
    e, m, inside = e[s], m[s], inside[s]
    whole = np.nonzero((e[3:] == e[:-3]))[0]
    q, out = np.stack([m[whole], m[whole + 1], m[whole + 3], m[whole + 2]], -1), inside[whole]
    odd = e[whole] % 3 == 1
    q[out == odd] = q[out == odd][:, ::-1]
    for _ in range(fit):
        h = cell * .2
        t = _f64([[1, 1, 1], [1, -1, -1], [-1, 1, -1], [-1, -1, 1]]) * h
        y = _beside(at, v, t)
        g = (y @ t) / (4 * h * h)
        d = -y.mean(1, keepdims=True) * g / np.maximum((g * g).sum(1, keepdims=True), 1e-12)
        v += d * np.minimum(1, .5 * cell / np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-30))
    # Cut along the shorter way across; along an edge, where one runs through.
    went = (_sharpened(at, v, q, cell) if fit else np.zeros(len(v), bool))[q]
    short = np.linalg.norm(v[q[:, 0]] - v[q[:, 2]], axis=1) <= np.linalg.norm(v[q[:, 1]] - v[q[:, 3]], axis=1)
    one, two = went[:, 0] & went[:, 2], went[:, 1] & went[:, 3]
    short = np.where(one != two, one, short)
    f_ = np.where(short[:, None], q[:, [0, 1, 2, 0, 2, 3]], q[:, [1, 2, 3, 1, 3, 0]]).reshape(-1, 3)
    o = Mesh(v, f_, mat=mat, _sure=bool(only))
    if only:
        return o, None, None
    edge = np.sort(f_[:, [0, 1, 1, 2, 2, 0]].reshape(-1, 2), 1)
    _, i, k = np.unique(edge @ np.int64([len(v), 1]), return_index=True, return_counts=True)
    return o, (v[edge[i[k == 1][0], 0]].round(4).tolist(), int((k == 1).sum()), *differs) if (k == 1).any() else None, steep


def _sharpened(at, v, q, cell):
    """Edges and points where they are, to the hair: a grid sees nothing of a blade where it is thinner than a cell, so its edge ends early and in steps. Each point of v
    beside which the skin turns back upon itself goes on along the middle of the wedge to where that ends, some cells far at most. Which points went, (n,) bool."""
    went = np.zeros(len(v), bool)
    # Which way each point's own side looks, by the field: the mesh itself is rough there.
    t = _f64([[1, 1, 1], [1, -1, -1], [-1, 1, -1], [-1, -1, 1]]) * cell * .02
    g = _beside(at, v, t) @ t / (4 * (cell * .02) ** 2)
    grows = np.maximum(np.linalg.norm(g, axis=1), 1e-30)
    g /= grows[:, None]
    a = g[q]
    turns = np.minimum(np.einsum("ijk,ijk->ij", a, a[:, [1, 2, 3, 0]]).min(1), np.einsum("ijk,ijk->ij", a[:, :2], a[:, 2:]).min(1)) < .5
    # An edge and not a crease: there the two sides look away from each other. A point that has both is left alone.
    h, z = (np.concatenate([x[:, i] - x[:, j] for i, j in ((0, 1), (1, 2), (2, 3), (3, 0), (0, 2), (1, 3))]) for x in (a, v[q]))
    who = np.concatenate([q[:, i] for i in (0, 1, 2, 3, 0, 1)] + [q[:, i] for i in (1, 2, 3, 0, 2, 3)])
    d = (h * z).sum(1)
    apart, near = (np.bincount(who, np.tile(np.maximum(x, 0), 2), len(v)) for x in (d, -d))
    r = np.unique(q[turns])
    r = r[near[r] < .1 * apart[r]]
    if not len(r):
        return went
    slot = np.full(len(v), -1)
    slot[r] = np.arange(len(r))
    b = q[(slot[q] >= 0).any(1)]
    m, w = np.repeat(slot[b].reshape(-1), 4), np.repeat(b[:, None], 4, 1).reshape(-1)
    m, n = m[m >= 0], g[w[m >= 0]]
    # Across the wedge: the way in which its two sides differ most; out of it: between the two, however many points each has.
    c = np.stack([np.bincount(m, n[:, i] * n[:, j], len(r)) for i in range(3) for j in range(3)], -1).reshape(-1, 3, 3)
    mean = np.stack([np.bincount(m, n[:, k], len(r)) for k in range(3)], -1) / np.bincount(m, minlength=len(r))[:, None]
    c -= mean[:, :, None] * mean[:, None, :] * np.bincount(m, minlength=len(r))[:, None, None]
    across = np.linalg.eigh(c)[1][:, :, 2]
    d = ((n - mean[m]) * across[m]).sum(1)
    o = np.zeros((len(r), 3))
    for u in (d > 0, d <= 0):
        x = np.stack([np.bincount(m[u], n[u, k] * d[u] ** 2, len(r)) for k in range(3)], -1)
        o += x / np.maximum(np.linalg.norm(x, axis=1, keepdims=True), 1e-30)
    o -= across * (o * across).sum(1, keepdims=True)
    long = np.linalg.norm(o, axis=1)
    o /= np.maximum(long, 1e-30)[:, None]
    keep = long > .02
    r, o, across, long = r[keep], o[keep], across[keep], long[keep]
    if not len(r):
        return went

    def middle(p, wide):
        """The place across from p where f is least, and f there."""
        t = np.linspace(-1, 1, 5) * wide
        y = at((p[:, None] + across[:, None] * t[None, :, None]).reshape(-1, 3)).reshape(len(p), 5)
        k = y.argmin(1)
        i = np.clip(k, 1, 3)
        a, b, d = (np.take_along_axis(y, (i + j)[:, None], 1)[:, 0] for j in (-1, 0, 1))
        w = np.where(a + d - 2 * b > 1e-12, .5 * (a - d) / np.maximum(a + d - 2 * b, 1e-12), 0)
        w = np.where(k == i, np.clip(w, -1, 1), k - i) * (t[1] - t[0]) + t[i]
        z = p + across * w[:, None]
        return z, at(z)

    # Out until it is past the end: how far is told by f and by how open the wedge is. Then closer from both sides.
    slope = grows[r] * long / 2
    p, y = middle(v[r] - o * .5 * cell, cell)
    keep = y < 0
    r, o, across, slope, p, y = r[keep], o[keep], across[keep], slope[keep], p[keep], y[keep]
    if not len(r):
        return went
    past, z, found = p.copy(), y.copy(), np.zeros(len(r), bool)
    for i in range(8):
        k = np.where(found, y / np.minimum(y - z, -1e-30), 0)
        k = np.clip(k, .1, .9) if i % 3 else k * 0 + .5
        w = np.where(found, ((past - p) * o).sum(1) * k, np.clip(-1.2 * y / slope, .3 * cell, 1.5 * cell))
        a, b = middle(p + o * w[:, None], cell * (.7 if i < 3 else .3))
        u = b < 0
        found |= ~u
        past[~u], z[~u] = a[~u], b[~u]
        p[u], y[u] = a[u], b[u]
    # One whose end was not found has no other side to go between.
    x = p + (past - p) * np.where(found, y / np.minimum(y - z, -1e-30), 0)[:, None]
    p = np.where((np.abs(at(x)) < .02 * cell * slope)[:, None], x, p)
    fine = found & (np.linalg.norm(p - v[r], axis=1) < 4 * cell)
    # None goes out alone: a spike that is, and no edge.
    r, o, p = r[fine], o[fine], p[fine]
    to = v.copy()
    to[r] = p
    slot[:] = -1
    slot[r] = np.arange(len(r))
    for _ in range(3):
        far = np.full(len(r), -np.inf)
        for i in range(4):
            m = slot[q[:, i]]
            for j in (1, 2, 3):
                k = m >= 0
                np.maximum.at(far, m[k], ((to[q[k, (i + j) % 4]] - p[m[k]]) * o[m[k]]).sum(1))
        back = (far < -1.2 * cell) & (to[r] == p).all(1)
        if not back.any():
            break
        to[r[back]] = v[r[back]]
    went[r[(to[r] == p).all(1)]] = True
    # One left behind among such that all went is between them, where the skin is; one that hangs off the skin is between those that do not.
    e = np.concatenate([q[:, [i, (i + 1) % 4]] for i in range(4)] + [q[:, [(i + 1) % 4, i]] for i in range(4)])
    off = np.abs(at(to)) > .1 * cell * grows
    many, all_ = np.bincount(e[:, 0], minlength=len(v)), np.bincount(e[:, 0], went[e[:, 1]], len(v))
    e = e[(off | (~went & (all_ == many)))[e[:, 0]] & ~off[e[:, 1]]]
    r, m, many = np.unique(e[:, 0], return_inverse=True, return_counts=True)
    if len(r):
        p = np.stack([np.bincount(m, to[e[:, 1], k], len(r)) for k in range(3)], -1) / many[:, None]
        k = np.abs(at(p)) < .05 * cell * grows[r]
        to[r[k]], went[r[k]] = p[k], went[r[k]] | (all_[r[k]] > 0)
    v[:] = to
    return went


def _roomy():
    """Linux gives a large array back at once and clears the next one page by page, which takes numpy longer than the sum itself: up to 2 GB stay with this Python for its
    next arrays instead. Not where MALLOC_.. in the environment says how it is to be."""
    if sys.platform.startswith("linux") and not any(k.startswith("MALLOC_") or k == "GLIBC_TUNABLES" for k in os.environ):
        try:
            of = ctypes.CDLL(None)
            of.gnu_get_libc_version
            of.mallopt(-3, 1 << 30), of.mallopt(-1, (1 << 31) - 1), of.mallopt(-2, 1 << 26)        # M_MMAP_THRESHOLD, M_TRIM_THRESHOLD, M_TOP_PAD
        except (OSError, AttributeError):
            pass


_roomy()


def _less_held():
    """What this Python has freed and holds for its next arrays goes back, before the program next door needs room for work of its own: where both are under one cap it is not there twice."""
    if sys.platform.startswith("linux"):
        try:
            ctypes.CDLL(None).malloc_trim(0)
        except (OSError, AttributeError):
            pass


# ---- sums: what a maker's own code asks of millions of places, done by the program's own C within this Python, on all threads
_SUMS = 8                   # what sums_is() answers when both sides mean the same


class _At(ctypes.Structure):
    _fields_ = [("p", ctypes.c_void_p), ("n", ctypes.c_size_t), ("wide", ctypes.c_uint32), ("fine", ctypes.c_uint32), ("threads", ctypes.c_uint32)]


def _sums():
    """The library of sums, and on how many threads: the program writes it out and says where it lies."""
    if "sums" not in _said:
        no = "noise(), cells(), strokes(), outline(), balls(), melt(), through(), flesh() and carve() are not to be had, all else is: "
        r = subprocess.run([_program(), "door", "sums"], capture_output=True, text=True)
        try:
            a = json.loads(r.stdout)
            of = ctypes.CDLL(a["path"])
            same = of.sums_is() == _SUMS
        except (ValueError, KeyError, TypeError):
            why = r.stderr.strip()
            raise Wrong(no + (why if why.startswith("relay-art: ") else f"{_program()} is older than this relay_art.py"), "set RELAY_ART to a relay-art that has them") from None
        except (OSError, AttributeError) as e:
            raise Wrong(f"{no}Python could not load them ({e})", "XDG_CACHE_HOME in a folder that programs may run from") from None
        if not same:
            raise Wrong(no + "relay_art.py is of another day than the program", "relay-art door relay_art.py writes it anew")
        for name in ("noise", "cells", "strokes", "outline", "balls", "melt", "relief", "through", "skin", "evened", "within", "nearest", "cracks"):
            getattr(of, "sums_" + name).restype = ctypes.c_int64
        of.sums_room.restype = of.sums_tree_room.restype = of.sums_cracks_room.restype = ctypes.c_size_t
        of.sums_tree.restype = None
        _said["sums"] = of, a["threads"]
    of, threads = _said["sums"]
    return of, getattr(_mine, "share", 0) or threads


def _c(x):
    return None if x is None else ctypes.c_void_p(x.ctypes.data)


def _fits(name, much, of, what="the thing itself"):
    """Refused where a number is larger than the whole it is for: millimetres, or 0 to 255, given for metres. much, of: metres, of: one, or places, across the whole of them."""
    if np.ndim(of):
        of = np.linalg.norm(np.ptp(_f64(of).reshape(-1, 3), axis=0)) if np.size(of) else 0
    much = float(np.max(np.abs(much), initial=0))
    if much > of > 0:
        raise Wrong(f"{name} is {much:.3g} m, and {what} is {of:.3g} m from end to end", "metres: 6 mm are .006")


def _numbers(who, name, x, kind=np.float64):
    try:
        x = np.asarray(x)
        x = x.astype(kind, copy=False) if x.dtype.kind in "fiub" else None
    except (ValueError, TypeError):
        x = None
    if x is None:
        raise Wrong(f"{who}: {name} is no array of numbers")
    return x


def _summed(who, p, outs, ask, room=0, wide=(2, 3)):
    """What `ask` puts into so many arrays (their kinds) of one number a place; p as it was looked at."""
    if not p.ndim or p.shape[-1] not in wide:
        raise Wrong(f"{who}: p is {p.shape}, and places are " + " or ".join(f"(n, {k})" for k in wide), "p[:, [0, 2]] is what the front sees of places" if wide == (2,) and p.shape[-1:] == (3,) else None)
    o = [np.empty(p.shape[:-1], k) for k in outs]
    if p.size:
        p = np.ascontiguousarray(p)
        of, threads = _sums()
        b = np.empty(of.sums_room(ctypes.c_size_t(room), ctypes.c_uint32(threads)) + 64, np.uint8) if room else None
        at = _At(p.ctypes.data, o[0].size, p.shape[-1], p.dtype == np.float64, threads)
        bad = ask(of, ctypes.byref(at), None if b is None else ctypes.c_void_p(b.ctypes.data + -b.ctypes.data % 64), *map(_c, o))
        if bad >= 0:
            i = np.unravel_index(bad, p.shape[:-1])
            raise Wrong(f"{who}: p[{', '.join(str(int(k)) for k in i)}] is {p[i].tolist()}, and a place is of numbers no larger than 1e9")
    return o


def _places(who, p):
    if isinstance(p, tuple) and len(p) in (2, 3) and {np.ndim(x) for x in p} == {0, 1}:
        p = np.stack(np.broadcast_arrays(*p), -1)                # (root, 0, 0): an array along one of them
    x = _numbers(who, "p", p, None) if not isinstance(p, np.ndarray) or p.dtype.kind not in "f" else p
    return x if x.dtype in (np.float32, np.float64) else x.astype(np.float64 if x.dtype.kind in "iu" else np.float32)


def _sizes(who, size, p):
    s = _numbers(who, "size", size)
    if s.shape not in ((), p.shape[-1:]) or not ((s >= 1e-9) & (s <= 1e9)).all():
        raise Wrong(f"{who}: size is {size!r}, and it is over 0, metres: one number, or one for each of the {p.shape[-1] if p.ndim else 3} columns of p")
    s = np.broadcast_to(s, p.shape[-1:])
    return (ctypes.c_double * 3)(*s, *[1.] * (3 - len(s))) if len(s) < 4 else None


def _seed(who, seed):
    try:
        return ctypes.c_uint32(int(seed) & 0xffffffff)
    except (ValueError, TypeError, OverflowError):
        raise Wrong(f"{who}: seed is {seed!r}, and it is a whole number") from None


_by_cells = threading.local()


def _ours(up=1):
    """Whether what called this (up=2: what called that) was called by this file itself: of such the maker knows nothing, and can change nothing of it."""
    return sys._getframe(up + 1).f_code.co_filename == __file__




def _too_fine(who, size, p):
    """Says, once, that places which go on evenly, as the pixels of a picture do, are too far apart for what is asked of them: strewn points say nothing of that."""
    q = p.reshape(-1, p.shape[-1]) if p.ndim > 1 else p[None]
    if len(q) < 4096 or getattr(_by_cells, "on", False) or _ours(2):
        return
    with np.errstate(all="ignore"):
        way = np.diff(np.asarray(q[np.linspace(0, len(q) - 3, 4096).astype(np.int64)[:, None] + np.arange(3)], np.float64), axis=1)
        long = np.linalg.norm(way[:, 0], axis=1)
        step = float(np.median(long))
        even = (np.linalg.norm(way[:, 1] - way[:, 0], axis=1) < .3 * step) & (long < 1.5 * step)
    small = float(np.max(size))
    if np.ndim(size) and step > 0 and even.mean() > .6 and step <= .1 and small >= 1.5 * step:
        _too_thin(who, np.asarray(size, np.float64), p, way[:, 0][even], step)
    # A picture has no pixels a hand apart: what goes on by so much is a count, of rings, of boards, and no places; and dice for whole ones of these are wanted.
    if not (step > 0 and even.mean() > .6 and small < 1.5 * step) or step > .1 or (key := ("fine", who, f"{small:.2g}")) in _heard:
        return
    _heard.add(key)
    # The first says what it is, three more only which; a small trial of a picture has them by the dozen.
    said = sum(k[0] == "fine" for k in _heard if isinstance(k, tuple))
    if said > 1:
        if said < 5:
            _say(f"{who}: size {small:.2g} too, {small / step:.1f} times the way between places" + (" (more such are not told)" if said == 4 else ""))
        return
    _say(f"{who}: size {small:.2g} is {small / step:.1f} times the way from one of your places to the next ({step:.2g}): no grain is left of it, only speckle or nothing. "
          f"It shows from 2.5 places on, {2.5e-3 / small:.2g} pixels a mm if these are metres of a picture: a larger one, or more of it there (unwrap(dense=))")


def _too_thin(who, size, p, way, step):
    """The same of what is drawn out, as the grain of wood: long enough, but across it no wider than a pixel, and so a row of dashes and smears when it is seen near."""
    far = [np.median(np.linalg.norm(way / size, axis=1))]
    if p.ndim > 2 and p.shape[0] > 2:                            # down the picture too, where it is one
        on = np.linspace(0, p[0].reshape(-1, p.shape[-1]).shape[0] * (len(p) - 1) - 1, 4096).astype(np.int64)
        q = p.reshape(-1, p.shape[-1])
        down = np.asarray(q[on + q.shape[0] // len(p)], np.float64) - q[on]
        if np.percentile(long := np.linalg.norm(down, axis=1), 90) < 1.5 * max(np.median(long), 1e-12) and np.median(long) < 4 * step:
            far.append(np.median(np.linalg.norm(down / size, axis=1)))
    if not max(far) * 1.5 > 1 or (key := ("thin", who, f"{size.min():.2g}")) in _heard:
        return
    first = not any(k[0] == "thin" for k in _heard if isinstance(k, tuple))
    _heard.add(key)
    if first:
        _say(f"{who}: size {', '.join(f'{x:.2g}' for x in size)} is across its grain {1 / max(far):.1f} times the way from one of your places to the next: lines a pixel wide, smeared when seen near. "
              f"It shows from 2.5 on: wider, or finer pixels across the grain (unwrap(along=))")


def noise(p, size=1, octaves=4, rough=.5, seed=0, ridge=False):
    """Smooth noise at places p (.., 3) or (.., 2), as float32, -1 .. 1 and NOT 0 .. 1: half of it lies within .22 of 0, a twentieth over .54, next to none over 1; for 0 .. 1: .5 + .5 * it. size: metres of its largest lumps, or one a column, drawn out:
    (.01, .01, .2). octaves: each half as large as the one before it and `rough` times as strong. ridge: 0 .. 1 instead, sharp crests at 1."""
    if isinstance(p, tuple) and len(p) in (2, 3) and any(np.ndim(x) for x in p):        # (along, 0, 0): a column each, a number for all
        p = np.stack(np.broadcast_arrays(*(np.asarray(x, np.float64) for x in p)), -1)
    p = _places("noise", p)
    given, size, seed = size, _sizes("noise", size, p), _seed("noise", seed)
    if not (np.ndim(octaves) == 0 and 1 <= octaves <= 32 and np.ndim(rough) == 0 and 0 <= rough <= 4):
        raise Wrong(f"noise: octaves is {octaves!r} and rough {rough!r}, and they are 1 to 32 and 0 to 4")
    _too_fine("noise", given, p)
    return _summed("noise", p, [np.float32], lambda of, at, room, o: of.sums_noise(at, size, ctypes.c_uint32(int(octaves)), ctypes.c_double(rough), seed, ctypes.c_uint32(bool(ridge)), o))[0]


def cells(p, size=1, seed=0, jitter=1):
    """Cells round strewn points, for scales, pits, pores (cracks are no net: m.crackle): near, next, which. near, next: how far the nearest point and the second are, in sizes of a cell and
    not in metres as strokes() has it: near * size is metres (next - near is 0 on the line between two cells); which: a float 0 .. 1 by dice, one all over a cell, to tell cells apart by: no index. size: metres, or one a column; jitter: 0 for an even grid."""
    p = _places("cells", p)
    given, size, seed = size, _sizes("cells", size, p), _seed("cells", seed)
    if not (np.ndim(jitter) == 0 and 0 <= jitter <= 1):
        raise Wrong(f"cells: jitter is {jitter!r}, and it is 0 to 1")
    _too_fine("cells", given, p)
    return tuple(_summed("cells", p, [np.float32] * 3, lambda of, at, room, *o: of.sums_cells(at, size, seed, ctypes.c_double(jitter), *o)))


def _strung(who, lines, wide, few):
    """Lines as one array of points, and where each begins."""
    if not isinstance(lines, np.ndarray) and len(lines) and np.ndim(lines[0]) == 1:
        lines = _numbers(who, "a line", lines)
    one = isinstance(lines, np.ndarray) and lines.ndim == 2
    lines = [_numbers(who, f"line {i}", x) for i, x in enumerate([lines] if one else lines)]
    for i, x in enumerate(lines):
        if x.ndim != 2 or x.shape[1] != wide or len(x) < few:
            raise Wrong(f"{who}: line {i} is {x.shape}, and it is (k, {wide}), {few} point{'s' * (few > 1)} or more, as p has {wide} columns")
        if not (np.abs(x) <= 1e9).all():
            j, k = _first(~(np.abs(x) <= 1e9))
            raise Wrong(f"{who}: line {i}[{j}, {k}] is {x[j, k]}")
    if not lines:
        raise Wrong(f"{who}: there is no line")
    first = np.cumsum([0] + [len(x) for x in lines])
    if first[-1] > 1 << 27:
        raise Wrong(f"{who}: {first[-1]} points of lines are too many")
    return one, lines, first.astype(np.uint32)


def _melts(who, melt, many, of):
    m = _numbers(who, "melt", melt, np.float32)
    if m.shape not in ((), (many,)) or not ((m >= 0) & (m <= 1e9)).all():
        raise Wrong(f"{who}: melt is one number, metres, 0 for none, or one for each of the {many} {of}")
    return np.ascontiguousarray(np.broadcast_to(m, (many,)))


def _off(p, lines, d, r):
    """Of many short lines that are to be drawn on the skin the places p lie on: how far off it half of each one lies, where that is more than a trifle: (how many, the middle one's), or None."""
    q, d = p.reshape(-1, 3), d.reshape(-1)
    long = np.array([np.linalg.norm(np.diff(l, axis=0), axis=1).sum() for l in lines])
    if len(lines) < 8 or len(q) < 4096 or getattr(_by_cells, "on", False) or not long.any():
        return None
    near = np.nonzero(d < .3 * np.percentile(long, 90))[0]
    if not len(near):
        return None
    near = near[::max(1, len(near) // 2000000)]
    i = near[:-1][np.linspace(0, len(near) - 2, 4096).astype(np.int64)] if len(near) > 4096 else near[:-1]
    step = float(np.median(np.linalg.norm(q[i + 1] - q[i], axis=1))) if len(i) else 0.
    far, which, along, wide = strokes(q[near], lines, r, where=True, on=False)
    of = which.astype(np.int64) * 8 + np.clip(along / np.array([max(len(l) - 1, 1) for l in lines])[which] * 8, 0, 7).astype(np.int64)
    far = far + wide
    first = np.lexsort((far, of))
    first = first[np.r_[True, np.diff(of[first]) > 0]]
    least, way, thick = np.full(8 * len(lines), np.nan), np.full((8 * len(lines), 3), np.nan), np.zeros(len(lines))
    least[of[first]] = far[first]
    every, l = _f64(np.concatenate(lines)), which[first]
    last = np.cumsum([len(x) for x in lines]) - 1
    a = along[first] + (last - [len(x) - 1 for x in lines])[l]
    k = np.minimum(a.astype(np.int64), last[l])
    way[of[first]] = q[near[first]] - every[k] - (a - k)[:, None] * (every[np.minimum(k + 1, last[l])] - every[k])
    least, way = least.reshape(-1, 8), (way / np.maximum(least, 1e-12)[:, None]).reshape(-1, 8, 3)
    np.maximum.at(thick, which, wide)
    whole = ~np.isnan(least).any(1)
    at = np.where(whole, np.median(np.where(whole[:, None], least, np.inf), 1), np.inf)
    # Certain only of thin marks that go along the skin, over or under it by the same all along: tubes, bones and what is strewn through the air lie near a skin too, and were never to be on it.
    even = whole & (np.ptp(np.where(whole[:, None], least, 0), axis=1) < .5 * at) & (np.linalg.norm(np.where(whole[:, None, None], way, 0).mean(1), axis=1) > .8) & (thick < .05 * long)
    met, off = at < .25 * long, (at < .25 * long) & (at > 3 * step) & (at > 1.5 * thick) & even
    return (int(off.sum()), float(np.median(at[off]))) if off.sum() >= 8 and off.sum() * 2 > met.sum() else None


def _laid(p, lines, d):
    """Lines laid on the places p they lie near, and where on each of the old ones its points are."""
    q, d = p.reshape(-1, 3), d.reshape(-1)
    long = [np.linalg.norm(np.diff(l, axis=0), axis=1).sum() for l in lines]
    near = q[d < .35 * max(long)]
    if not len(near):
        return lines, [np.arange(len(l), dtype=np.float64) for l in lines]
    tree, on, at = _Near(near), [], []
    for l in lines:
        k = np.arange((len(l) - 1) * (n := max(1, -(-32 // max(len(l) - 1, 1)))) + 1) / n
        on.append(np.stack([np.interp(k, np.arange(len(l)), l[:, c]) for c in range(3)], 1))
        at.append(k)
    first = np.cumsum([0] + [len(x) for x in on])
    off = near[tree(np.concatenate(on))] - np.concatenate(on)
    for i, l in enumerate(long):
        o = off[first[i]:first[i + 1]]
        o = np.where((np.linalg.norm(o, axis=1) < .35 * l)[:, None], o, 0)
        # A place is a pixel's middle: by those beside it a line does not go in steps.
        by = np.pad(o, ((2, 2), (0, 0)), "edge")
        on[i] = on[i] + sum(w * by[k:k + len(o)] for k, w in enumerate((1, 2, 3, 2, 1))) / 9
    return on, at


def strokes(p, lines, r=0, melt=0, where=False, up=None, on=None):
    """How far places p are from strokes along lines, below 0 inside, float32: tapered tubes with round ends, or with r=0 the lines themselves. lines: one, points (k, 3), or a
    list of them; (k, 2) where p is flat. r: their radius, one number, one a line, for each line an array, one a point, or one array for all points of all lines. melt: metres in which one line flows into another.
    Where two run alike, as two pieces of a limb do at its joint, nothing swells; where they meet at an angle they are rounded.
    up: a section that is no circle, a limb, a blade, a strap: which way is over it, (3,) or one a point (k, 3), or that for each line; r is then (across, over) or (across, over, under),
    halves of it, metres, or one of these a point, (k, 2) or (k, 3), over 0.
    on=True: scratches, seams, veins: each line is laid on the skin that p lies on first, where it is near it; over or under it a line is drawn short and fat.
    where=True: d, which, along, wide: the nearest line's number, where on it (2.5: halfway from its point 2 to 3; np.interp(along, range(k), yours)) and its radius there, across."""
    p = _places("strokes", p)
    wide = p.shape[-1] if p.ndim and p.shape[-1] in (2, 3) else 3
    one, lines, first = _strung("strokes", lines, wide, 1)
    if on:
        if wide != 3 or up is not None or not p.size:
            raise Wrong("strokes: on=True lays lines on a skin, places (.., 3), and they have no up=")
        laid, at_ = _laid(p, lines, strokes(p, lines, on=False))
        rs = [np.interp(k, np.arange(len(l)), np.broadcast_to(x, len(l))) for x, l, k in zip(_rounds(r, one, lines), lines, at_)]
        o = strokes(p, laid, rs, melt, where, on=False)
        if where:
            first = np.cumsum([0] + [len(k) for k in at_])
            k, whole = o[2].astype(np.int64), np.concatenate(at_)
            k = np.minimum(k, np.diff(first)[o[1]] - 1)
            a = whole[first[o[1]] + k]
            o = (o[0], o[1], np.float32(a + (o[2] - k) * (whole[np.minimum(first[o[1]] + k + 1, first[o[1] + 1] - 1)] - a)), o[3])
        return o
    rs, up = (_rounds(r, one, lines), None) if up is None else _ovals(r, up, one, lines, wide)
    if one and up is None and len(lines[0]) == 2 and isinstance(r, (tuple, list)) and 0 < (long := float(np.linalg.norm(_f64(lines[0][1]) - lines[0][0]))) <= abs(rs[0][0] - rs[0][1]):
        _shown({"wrong": [f"strokes: r=({rs[0][0]:g}, {rs[0][1]:g}) is the radius at its first place and at its last, which lie {long:.3g} m apart: the large end holds all of it, and it is a ball. Fix: one number, or up= for (across, over)"]})
    up_, v, rs = up is not None, np.zeros((first[-1], 3)), np.ascontiguousarray(np.concatenate(rs), np.float64)
    v[:, :wide] = np.concatenate(lines)
    melt = _melts("strokes", melt, len(lines), "lines")
    outs = [np.float32, np.int32, np.float32, np.float32] if where else [np.float32]
    o = _summed("strokes", p, outs, lambda of, at, room, d, *w: of.sums_strokes(at, _c(v), _c(rs), _c(up), _c(first), ctypes.c_uint32(len(lines)), _c(melt), room, d, *(w or (None,) * 3)), room=len(v))
    if on is None and wide == 3 and not up_ and len(lines) >= 8 and not _ours() and (key := ("strokes", hash(v.tobytes()))) not in _heard and (off := _off(p, lines, o[0], r)):
        _heard.add(key)         # of these lines once, whichever places are asked next
        _shown({"wrong": [f"strokes: {off[0]} of {len(lines)} lines lie {off[1] * 1e3:.2g} mm off the skin your places are on, over half of their length and more: " + ("they are drawn" if (rs > 0).any() else "drawn finer than that they come out") + " short and fat there, or not at all. Fix: on=True lays them on it; on=False if they are meant to"]})
    return tuple(o) if where else o[0]


def _in_lines(x, one, lines):
    """Numbers for all points of all lines in one array, line after line: as a list, one array a line."""
    many = sum(map(len, lines))
    return np.split(x, np.cumsum([len(l) for l in lines])[:-1]) if not one and len(lines) != many and isinstance(x, np.ndarray) and x.ndim and len(x) == many and x.dtype != object else x


def _rounds(r, one, lines):
    """Radii of strokes, (k,) a line."""
    r = _in_lines(r, one, lines)
    try:
        rs = [r] * len(lines) if np.ndim(r) == 0 or one or (len(lines) == 1 and np.shape(r) == (len(lines[0]),)) else list(r)
    except ValueError:      # arrays of unlike lengths
        rs = list(r)
    if len(rs) != len(lines):
        raise Wrong(f"strokes: r is for {len(rs)} lines, and there are {len(lines)}", f"one number, a list with a number or an array for each line, or one array for all their {sum(map(len, lines))} points, line after line")
    for i, (x, l) in enumerate(zip(rs, lines)):
        x = _numbers("strokes", f"r of line {i}", x)
        if x.shape not in ((), (1,), (len(l),)) or not ((x >= 0) & (x <= 1e9)).all():
            raise Wrong(f"strokes: r of line {i} is {x.shape}, and it is one number, or one for each of its {len(l)} points, 0 or more", "up=, which way is over, for (across, over)" if x.ndim == 2 else None)
        rs[i] = np.broadcast_to(x, (len(l),))
    return rs


def _ovals(r, up, one, lines, wide):
    """Sections of strokes, (k, 3) a line: across, over, under; and which way is over, (all points, 3), 1 long."""
    if wide != 3:
        raise Wrong("strokes: up= is for places (.., 3): a flat line has no section")

    def each(name, x, whole):
        try:
            shape = np.shape(x)
        except ValueError:      # arrays of unlike lengths, one a line
            shape = None
        if shape is not None and (by := _in_lines(x, one, lines)) is not x:
            return by
        if shape in whole or one or (len(lines) == 1 and shape is not None and len(shape) == 2 and (shape[0] != 1 or len(lines[0]) == 1)):
            return [x] * len(lines)
        if shape == () or len(x) != len(lines):
            raise Wrong(f"strokes: {name} is for {len(x) if shape != () else 1} lines, and there are {len(lines)}")
        return list(x)
    rs, ups = each("r", r, ((), (2,), (3,))), each("up", up, ((3,),))
    o, ways = [], []
    for i, l in enumerate(lines):
        x, u, k = _numbers("strokes", f"r of line {i}", rs[i]), _numbers("strokes", f"up of line {i}", ups[i]), len(l)
        if x.shape not in ((), (2,), (3,), (k, 2), (k, 3)) or not ((x >= 1e-9) & (x <= 1e9)).all():
            raise Wrong(f"strokes: r of line {i} is {x.shape}, and with up= it is (across, over) or (across, over, under), or one of these for each of its {k} points, over 0")
        x = np.broadcast_to(x, (k, x.shape[-1] if x.ndim else 3))
        o.append(np.concatenate([x, x[:, 1:]], 1) if x.shape[1] == 2 else x)
        if u.shape not in ((3,), (k, 3)) or not (np.linalg.norm(u, axis=-1) > 1e-9).all():
            raise Wrong(f"strokes: up of line {i} is {u.shape}, and it is one way, (3,), or one for each of its {k} points, and none of them 0")
        u = np.broadcast_to(u / np.linalg.norm(u, axis=-1, keepdims=True), (k, 3))
        ways.append(u)
        e = np.diff(l, axis=0)
        long = np.linalg.norm(e, axis=1)
        e = e / np.maximum(long, 1e-300)[:, None]
        a, b = (v - e * (v * e).sum(1, keepdims=True) for v in (u[:-1], u[1:]))
        bad = (long >= 1e-12) & ((np.minimum((a * a).sum(1), (b * b).sum(1)) < .01) | ((a * b).sum(1) < -.5 * np.linalg.norm(a, axis=1) * np.linalg.norm(b, axis=1)))
        if bad.any():
            raise Wrong(f"strokes: up of line {i} runs along the line, or turns round, between its points {_first(bad)[0]} and {_first(bad)[0] + 1}", "up= one way for each point, (k, 3), square to the line there")
    return o, np.ascontiguousarray(np.concatenate(ways), np.float64)


class _Relief(ctypes.Structure):
    _fields_ = [(k, ctypes.c_void_p) for k in ("points", "up", "of", "first")] + [("lines", ctypes.c_uint32)] + [(k, ctypes.c_void_p) for k in ("way", "flow", "foot", "section", "start", "rows", "columns")]


def _smooth(x, step, wide):
    """Rows of numbers as points of a smooth line: through each, about `step` of its places apart, bent at one that stands twice; places are the first `wide` columns; what stands behind them stays between its neighbours."""
    long = np.linalg.norm(np.diff(x[:, :wide], axis=0), axis=1)
    twice = np.nonzero(long < 1e-12)[0]
    o = []
    for a, b in zip(np.r_[0, twice + 1], np.r_[twice + 1, len(x)]):
        q = x[a:b]
        if len(q) < 2:
            continue
        way = long[a:b - 1]
        n = np.maximum(np.ceil(way / step), 1).astype(int)
        i = np.repeat(np.arange(len(way)), n)
        t = ((np.arange(n.sum()) - np.repeat(np.cumsum(n) - n, n)) / n[i])[:, None]
        # Through each point it goes as from the one before to the one behind it, the nearer of them more: no loops where points lie unevenly.
        s = np.diff(q, axis=0) / way[:, None]
        m = np.concatenate([s[:1], (s[:-1] * way[1:, None] + s[1:] * way[:-1, None]) / (way[:-1] + way[1:])[:, None], s[-1:]]) if len(s) > 1 else np.concatenate([s, s])
        l = way[i, None]
        y = (1 + 2 * t) * (1 - t) ** 2 * q[i] + t * (1 - t) ** 2 * l * m[i] + t * t * (3 - 2 * t) * q[i + 1] - t * t * (1 - t) * l * m[i + 1]
        y[:, wide:] = np.clip(y[:, wide:], np.minimum(q[i], q[i + 1])[:, wide:], np.maximum(q[i], q[i + 1])[:, wide:])
        o += [y, q[-1:]]
    y = np.concatenate(o) if o else x[:1]
    return y[np.r_[True, np.linalg.norm(np.diff(y[:, :wide], axis=0), axis=1) > 1e-12]]


def _evened(x, wide, p):
    """Numbers along a line, each the mean of those within half the stroke's width of it."""
    k = int(round(float(np.max(wide)) / max(float(np.linalg.norm(np.diff(p, axis=0), axis=1).mean()), 1e-12)))
    k = min(max(k, 1), max((len(x) - 1) // 2, 0))
    if not k:
        return x
    y = np.cumsum(np.concatenate([np.zeros((1, x.shape[1])), np.pad(x, ((k, k), (0, 0)), mode="edge")]), axis=0)
    return (y[2 * k + 1:] - y[:-2 * k - 1]) / (2 * k + 1)


class _Near:
    """Which of many points is nearest to each place."""
    def __init__(self, v):
        self.n, of = len(v), _sums()[0]
        v = np.ascontiguousarray(v, np.float64)
        self.tree = np.empty((of.sums_tree_room(ctypes.c_size_t(self.n)) + 7) // 8, np.float64)
        of.sums_tree(_c(v), ctypes.c_size_t(self.n), _c(self.tree))

    def __call__(self, p):
        return _summed("carve", p, [np.int32], lambda of, at, room, o: of.sums_nearest(at, _c(self.tree), ctypes.c_size_t(self.n), o, None), wide=(3,))[0]


def _strewn(a, b, c, area, n, dice):
    """n places all over triangles with corners a, b, c, evenly: (places, which triangle, how much of each corner)."""
    i = np.minimum(np.searchsorted(np.cumsum(area), (np.arange(n) + dice.random(n)) * (area.sum() / n)), len(area) - 1)
    s = dice.random((n, 2))
    s[s.sum(1) > 1] = 1 - s[s.sum(1) > 1]
    s = np.c_[1 - s.sum(1), s]
    return a[i] * s[:, :1] + b[i] * s[:, 1:2] + c[i] * s[:, 2:], i, s


class _Touched:
    """Where things touch, rub, drip and lie on a mesh, as m.touched() works it out. w(p, n), of places and the way out of the skin there, maps["p"] and maps["n"] of a bake, gives by place:
    touch metres to the nearest of by=, hand 0 where no finger comes .. 1 where it rubs, runs 0 .. 1 how much water comes down over it, lies 0 .. 1 where that stays."""
    def __init__(self, m, by, hand, source):
        by = [by] if isinstance(by, Mesh) else list(by)
        for x in by:
            if not isinstance(x, Mesh):
                raise Wrong(f"touched: by is the other meshes, where they lie, and one of them is {type(x).__name__}")
            x.right()
        m.right()
        size = float(np.linalg.norm(np.ptp(_f64(m.v), axis=0)))
        if np.ndim(hand) or not isinstance(hand, (int, float, np.number)) or not 0 < hand < size:
            raise Wrong(f"touched: hand is {hand!r}, and it is the radius of what rubs, metres, less than the mesh is long: a finger .008, a palm .03, the ground .2")
        self.hand = float(hand)
        dice = np.random.default_rng(1)

        def points(ms, most):
            """Places on them, no farther apart than they say: (places, ways out, how far apart)."""
            v, f = np.concatenate([_f64(x.v) for x in ms]), np.concatenate([np.asarray(x.f, np.int64) + k for x, k in zip(ms, np.cumsum([0] + [len(x.v) for x in ms]))])
            a, b, c = (v[f[:, k]] for k in range(3))
            n = np.cross(b - a, c - a)
            area = np.linalg.norm(n, axis=1) / 2
            if not area.sum() > 0:
                raise Wrong("touched: a mesh of it has no skin: every triangle is without area")
            step = max(float(np.sqrt(area.sum() / 1.5e6)), most)
            p, i, _ = _strewn(a, b, c, area, int(np.ceil(area.sum() / step ** 2)) + 16, dice)
            return p, n[i] / (2 * area[i])[:, None], step
        self.by = None
        if by:
            x, w, step = points(by, size * 4e-4)
            few = max(1, min(64, len(x) // 2000))                   # far off every 64th will do, and is found far sooner
            self.by = [(x[::few], w[::few], step * few ** .5), (x, w, step)]
            self.by = [(_Near(x), x, w, step) for x, w, step in self.by]
        x = points([m, *by], self.hand * .15)[0]
        self.all = _Near(x), x
        # Water: the skin in small cells, each giving what it has to the steepest way down.
        p, n, _ = points([m], size * 5e-4)
        h = self.cell = max(float(np.sqrt(len(p) * _ ** 2 / 2.5e5)), 2.2 * _)
        k = np.floor(p / h).astype(np.int64)
        k -= k.min(0) - 2
        wide = k.max(0) + 3
        key = (k[:, 0] * wide[1] + k[:, 1]) * wide[2] + k[:, 2]
        key, to, many = np.unique(key, return_inverse=True, return_counts=True)
        to = to.reshape(-1)
        mid = np.stack([np.bincount(to, p[:, j]) for j in range(3)], 1) / many[:, None]
        way = np.stack([np.bincount(to, n[:, j]) for j in range(3)], 1) / many[:, None]
        here, beside = np.arange(len(key)), []
        for x, y, z in np.ndindex(3, 3, 3):
            o = key + ((x - 1) * wide[1] + y - 1) * wide[2] + z - 1
            j = np.minimum(np.searchsorted(key, o), len(key) - 1)
            off = mid - mid[j]
            same = (key[j] == o) & ((way * way[j]).sum(1) > -.2)
            ok = same & (off[:, 2] > 1e-9)
            beside.append((j, same, np.where(ok, off[:, 2] / np.maximum(np.linalg.norm(off, axis=1), 1e-12), 0).astype(np.float32)))
        if source is None:
            much = np.clip(way[:, 2], 0, 1) + .02
        else:
            q = [source] if isinstance(source, (Mesh, np.ndarray)) or np.ndim(source[0]) == 1 else list(source)
            q = np.concatenate([_f64(x.v if isinstance(x, Mesh) else x).reshape(-1, 3) for x in q])
            much = (np.linalg.norm(mid - q[_Near(q)(mid)], axis=1) < 1.5 * h).astype(np.float64)
            if not much.any():
                raise Wrong("touched: no place of source= lies on the mesh", "metres, where the mesh lies")
        # Ten rains, each finding its way a little otherwise, for no drop runs as the last did; in each what a place has goes twice as far at each turn, and stays where its way ends.
        runs, lies, flat = 0, 0, way[:, 2] > -.1
        for rain in range(10):
            stray, down, steep = np.random.default_rng(rain).random(len(key), np.float32) * .5, here, np.full(len(key), 1e-3, np.float32)
            for j, _, s in beside:
                s = s + stray[j] * s
                down, steep = np.where(s > steep, j, down), np.maximum(s, steep)
            end = down == here
            had, to = np.append(much, 0.), np.append(np.where(end, len(key), down), len(key))
            while (to < len(key)).any():
                had = had + np.bincount(to, had, len(had))
                had[-1] = 0
                to = to[to]
            runs, lies = runs + had[:-1] / 10, lies + had[:-1] * (end & flat) / 10

        def spread(x, times):
            for _ in range(times):
                x = sum(x[j] * same for j, same, _ in beside) / many
            return x
        many = sum(same for _, same, _ in beside)
        runs, lies = spread(runs, 1), spread(lies, 8) * 8 * np.clip(way[:, 2] + .3, 0, 1)     # what stays stands wider than one cell
        top = max(np.log1p(np.percentile(runs[runs > 0], 99)), 1e-9)
        self._mid, self._runs, self._lies = _Near(mid), *(np.clip(np.log1p(x) / top, 0, 1).astype(np.float32) for x in (runs, lies))

    def __call__(self, p, n):
        p = _places("touched", p)
        n = _numbers("touched", "n", n, np.float32)
        if not p.ndim or p.shape[-1] != 3 or n.shape != p.shape:
            raise Wrong(f"touched: p is {p.shape} and n {n.shape}: places (.., 3), and the way out of the skin at each")
        o = _Cracked()
        o.touch = np.full(p.shape[:-1], np.inf, np.float32)
        if self.by:
            def far(which, p):
                near, x, w, step = which
                i = near(p)
                q = p - x[i]
                out, far = np.abs((q * w[i]).sum(-1)), np.linalg.norm(q, axis=-1)
                return np.where(far * far - out * out < 2 * step * step, out, far).astype(np.float32)
            o.touch = far(self.by[0], p)
            near = o.touch < 6 * self.by[0][3]
            o.touch[near] = far(self.by[1], p[near])
        near, x = self.all
        c = (p + n * self.hand).astype(np.float64)
        o.hand = np.clip((np.linalg.norm(c - x[near(c)], axis=-1) / self.hand - .6) / .38, 0, 1).astype(np.float32)
        runs, lies = np.zeros(p.shape[:-1], np.float32), np.zeros(p.shape[:-1], np.float32)
        for k in range(4):                                          # between the cells' middles by turns, so that no cell shows
            j = self._mid((p + self.cell * .45 * np.stack([noise(p, self.cell * 1.5, 1, seed=k * 3 + a) for a in range(3)], -1)).astype(p.dtype))
            runs, lies = runs + self._runs[j] / 4, lies + self._lies[j] / 4
        o.runs, o.lies = runs, lies
        return o


class _CracksAt(ctypes.Structure):
    _fields_ = [("bit", ctypes.c_void_p), ("much", ctypes.c_void_p), ("bits", ctypes.c_size_t), ("site", ctypes.c_void_p), ("sites", ctypes.c_size_t), ("deep", ctypes.c_double), ("apart", ctypes.c_double), ("half", ctypes.c_void_p)]


class _Cracked:
    """What a place has of a crackle(): see _Crackle."""
    def __init__(self, **a):
        self.__dict__.update(a)

    def __repr__(self):
        return "crackle at places: " + " ".join(self.__dict__)


class _Crackle:
    """Cracks of a layer, as m.crackle() works them out. c(p, n), of places p (.., 3) and the way out of the skin there, maps["p"] and maps["n"] of a bake, gives by place:
    far metres to the nearest crack, wide metres of it, age 1 the first .. 0 the last, line 0 .. 1 how much of the pixel it takes (pixel= metres, by itself from p), plate a number of the piece it lies in,
    dice 0 .. 1 by plate, lift metres its rim stands up, high metres of all its relief, rim, shoulder and down in the crack: dented(high + yours), dark 0 .. 1 how little light comes down there: its colour by that, not by line, lost True where the piece has fallen. c.lines: (k, 2, 3) all pieces of cracks, c.area: square metres by plate."""
    def __init__(self, m, thick, much, shrink, grain, across, pull, weak, starts, rough, curl, lost, rub, seed):
        for name, x, lo, hi in (("much", much, 0, 1), ("shrink", shrink, 0, 1), ("across", across, .05, 20), ("rough", rough, 0, 4), ("curl", curl, 0, 20), ("lost", lost, 0, 1)):
            if np.ndim(x) or not isinstance(x, (int, float, np.number)) or not lo <= x <= hi:
                raise Wrong(f"crackle: {name} is {x!r}, and it is one number, {lo} to {hi}")
        m.right()
        v, f = _f64(m.v), np.asarray(m.f, np.int64)
        size = float(np.linalg.norm(np.ptp(v, axis=0)))
        _, first, to = np.unique(np.round(v / max(size * 1e-7, 1e-12)), axis=0, return_index=True, return_inverse=True)
        at, tri = v[first], to.reshape(-1)[f]
        good = np.flatnonzero((tri[:, 0] != tri[:, 1]) & (tri[:, 1] != tri[:, 2]) & (tri[:, 0] != tri[:, 2]))
        a, b, c = (v[f[good, k]] for k in range(3))
        area = np.linalg.norm(np.cross(b - a, c - a), axis=1) / 2
        dice = np.random.default_rng(int(_seed("crackle", seed).value))

        def told(name, x, lo, hi, p, by, usual):
            """What the maker says of one thing, at the sites."""
            if x is None:
                return np.full(len(p), usual, np.float32)
            x = x(p) if callable(x) else x
            x = _numbers("crackle", name, x)
            if x.ndim == 1 and len(x) == len(v) != len(p):
                x = (x[f[good[by[0]]]] * by[1]).sum(1)
            if x.shape not in ((), (len(p),)):
                raise Wrong(f"crackle: {name} is {x.shape}, and it is one number, one by point, ({len(v)},), or a function of places (n, 3) that gives (n,)")
            if not (np.isfinite(x).all() and x.min(initial=lo) >= lo and x.max(initial=lo) <= hi):
                raise Wrong(f"crackle: {name} is {x.min():.3g} to {x.max():.3g}, and it lies within {lo:g} to {hi:g}")
            return np.broadcast_to(x, (len(p),)).astype(np.float32)

        def strewn(n):
            p, i, s = _strewn(a, b, c, area, n, dice)
            return p, (i, s)
        if not len(good) or not area.sum() > 0:
            raise Wrong("crackle: the mesh has no skin: every triangle is without area")
        p, by = strewn(4096)
        t = told("thick", thick, 1e-7, 1e3, p, by, 0)
        _fits("crackle: thick", t, size, "the mesh")
        thin = float(t.min()) * 2.5                                 # a crack takes the pull away over some two and a half thicknesses
        n = 3 * area.sum() / thin ** 2
        if n > 1.2e7:
            raise Wrong(f"crackle: a layer {t.min():.2g} m thick on {area.sum():.3g} square metres has over {n / 12 / 1e6:.2g} million plates", "thicker, for plates a few pixels wide at least; or only what has it and is seen near: m['Paint'].crackle(..), m[mask]")
        p, by = strewn(max(int(np.ceil(n)), 16))
        t = np.maximum(told("thick", thick, 1e-7, 1e3, p, by, 0), t.min())
        if t.max() > t.min():
            on = dice.random(len(p)) < (t.min() / t) ** 2
            p, by, t = p[on], (by[0][on], by[1][on]), t[on]
        deep = 2.5 * t
        each = area.sum() / n * (t / t.min()) ** 2 if t.max() > t.min() else np.full(len(p), area.sum() / len(p))
        u = np.maximum(told("pull", pull, 0, 100, p, by, 1), 0)
        w = told("weak", weak, 0, 1, p, by, 0)
        if grain is not None:
            g = _numbers("crackle", "grain", grain(p) if callable(grain) else grain)
            if g.shape == (len(v), 3) and not callable(grain):
                g = (g[f[good[by[0]]]] * by[1][..., None]).sum(1)
            if g.shape not in ((3,), (len(p), 3)) or not np.isfinite(g).all():
                raise Wrong(f"crackle: grain is {g.shape}, and it is a way, (x, y, z), one by point, ({len(v)}, 3), or a function of places (n, 3) that gives one each, (n, 3)")
            grain = np.broadcast_to(g, (len(p), 3)).astype(np.float32)
        starts = [starts] if isinstance(starts, Mesh) or isinstance(starts, np.ndarray) else list(starts)
        if starts and not isinstance(starts[0], (Mesh, np.ndarray)) and np.ndim(starts[0]) == 1:
            starts = [np.asarray(starts)]
        for x in starts:
            x = _f64(x.v if isinstance(x, Mesh) else x)
            if x.ndim != 2 or x.shape[1] != 3 or not len(x) or not np.isfinite(x).all():
                raise Wrong(f"crackle: starts is meshes, or places (k, 3), not {x.shape}")
            i = _Near(x)(p)
            w = np.maximum(w, np.clip(1.6 - np.linalg.norm(p - x[i], axis=1) / deep, 0, 1))
        # No layer is as thick, nor as good, everywhere: where it is not, it goes first.
        u = u * np.exp(.16 * noise(p, float(np.median(deep)) * 12, 2, seed=seed + 11))
        bear = (.8 + .45 * dice.random(len(p))) * (1 - .55 * w)
        self.end = .95 + 2.2 * much
        d = {"at": p.astype(np.float32), "tri": good[by[0]].astype(np.uint32), "pull": u.astype(np.float32), "bear": bear.astype(np.float32), "deep": deep.astype(np.float32)}
        if grain is not None:
            d["grain"] = grain
        o = _job("cracks", [{"v": at.astype(np.float32), "f": self._whole(tri)}, d], across=float(across), far=self.end, rough=float(rough), sharp=.64, seed=int(seed) & 0xffffffff)
        x, of, meets, plate = (o["arrays"][k] for k in ("bits", "of", "meets", "plate"))
        self._bit, self._site, self._plate = np.ascontiguousarray(x[:, :9]), d["at"], plate.reshape(-1).astype(np.int64)
        self._plate[self._plate == 0xffffffff] = -1
        self.deep, self._apart, self.plates, self.cracks, self._seed = float(np.median(deep)), 1.5 * float(deep.max()), int(o["plates"]), int(o["cracks"]), seed
        born = x[:, 9]
        self._age = np.clip((self.end - born) / max(self.end - .75, 1e-6), 0, 1).astype(np.float32)
        near = _Near(p)((x[:, :3] + x[:, 3:6]) / 2) if len(x) else np.zeros(0, np.int64)
        self._deep = deep[near].astype(np.float32)
        self._wide = (2.6 * shrink * self._deep * x[:, 10] * (.3 + .7 * self._age)).astype(np.float32)
        self._side, self._of, self._round = of[:, 1:].astype(np.int64), of[:, 0].astype(np.int64), None
        self._side[self._side == 0xffffffff] = -1
        self._ends = self._widths(meets) if len(x) else np.zeros((0, 2))
        self._wide = self._ends.mean(1).astype(np.float32)
        on = self._plate >= 0
        self.area = np.maximum(np.bincount(self._plate[on], each[on], self.plates), float(each.min()) / 3)     # one so small that no place lies in it
        self._dice = np.random.default_rng(int(seed) % 2 ** 32 + 5).random(self.plates + 1).astype(np.float32)
        self.lines, self.curl, self.thick = x[:, :6].reshape(-1, 2, 3), curl, t
        r = told("rub", rub, 0, 100, p, by, 0)
        self._gone = np.zeros(self.plates + 1, bool)
        self._meets = np.zeros((0, 3)), np.zeros(0)
        if lost and self.plates:
            # What falls: first the small, what is rubbed, what lies between old cracks, and beside what fell already.
            whole = np.maximum(np.bincount(self._plate[on], None, self.plates), 1)
            # Places of a plate: those that lie in it, and the cracks round it.
            m_, x_ = np.repeat((self._bit[:, :3].astype(np.float64) + self._bit[:, 3:6]) / 2, 2, 0), self._side.reshape(-1)
            m_, x_ = np.concatenate([p[on], m_[x_ >= 0]]), np.concatenate([self._plate[on], x_[x_ >= 0]])
            self._mid = np.zeros((self.plates + 1, 3))
            self._mid[:-1] = np.stack([np.bincount(x_, m_[:, k], self.plates) for k in range(3)], 1) / np.maximum(np.bincount(x_, None, self.plates), 1)[:, None]
            mean = lambda y: np.bincount(self._plate[on], y[on], self.plates) / whole
            old = sum(np.bincount(np.where(self._side[:, k] < 0, self.plates, self._side[:, k]), self._age, self.plates + 1) for k in (0, 1))[:-1] / np.maximum(sum(np.bincount(np.where(self._side[:, k] < 0, self.plates, self._side[:, k]), None, self.plates + 1) for k in (0, 1))[:-1], 1)
            score = 1.1 * mean(noise(p, self.deep * 14, 3, seed=seed + 21)) + .5 * self._dice[:-1] + 2.2 * mean(r) + .5 * old - .22 * np.log(np.maximum(self.area, 1e-30) / max(np.median(self.area), 1e-30))
            # A sheet that hardly cracked holds.
            score = np.where(self.area > 40 * self.deep ** 2, -np.inf, score)
            i = np.argsort(-score, kind="stable")
            i = i[np.isfinite(score[i])]
            left = lost * self.area.sum()
            if len(meets):
                q = np.random.default_rng(int(seed) % 2 ** 32 + 9).random(len(meets))
                far = self.deep * .6 * q ** 2 * np.clip(.5 + r[_Near(p)(meets[:, :3])], 0, 1.3)
                keep = q > 1 - min(.5, 1.5 * lost)
                off = 2.8 * (far[keep] ** 2).sum()                  # square metres of corners
                far *= min(1, (.5 * left / max(off, 1e-300)) ** .5)
                left -= min(off, .5 * left)
                self._meets = meets[keep, :3].astype(np.float64), far[keep]
            self._gone[i[np.cumsum(self.area[i]) <= left]] = True

    @staticmethod
    def _whole(f):
        return f.astype(np.uint32)

    def _widths(self, meets):
        """How wide each piece is at its two ends, (k, 2): it goes over from piece to piece, thins out where it comes to an older one and to nothing where it ends by itself. And which piece goes on in the next, and
        which two begin at one place and go opposite ways."""
        a, b = self._bit[:, :3].astype(np.float64), self._bit[:, 3:6].astype(np.float64)
        n, i = len(a), np.arange(len(a))
        goes = np.append((a[1:] == b[:-1]).all(1) & (self._of[1:] == self._of[:-1]), False)
        first = np.searchsorted(self._of, self._of)
        k = i[(i > 0) & (first < i) & ~np.append(False, goes[:-1])]
        k = k[(a[k] == a[first[k]]).all(1)]
        self._goes, self._both = i[goes], (k, first[k])
        w = np.repeat(self._wide[:, None].astype(np.float64), 2, 1)
        for _ in range(6):
            k = self._goes
            w[k, 1] = w[k + 1, 0] = (w[k, 1] + w[k + 1, 0]) / 2
            k, q = self._both
            w[k, 0] = w[q, 0] = (w[k, 0] + w[q, 0]) / 2
            w[:] = w * .5 + w.mean(1, keepdims=True) * .5
        k = self._goes
        w[k, 1] = w[k + 1, 0] = (w[k, 1] + w[k + 1, 0]) / 2
        # Metres still to go to its end.
        long_ = np.linalg.norm(b - a, axis=1)
        run = np.append(0, np.cumsum(~goes)[:-1])
        ends, all_ = np.flatnonzero(~goes), np.cumsum(long_)
        left = all_[ends][run] - all_
        left = np.stack([left + long_, left], 1) / np.maximum(self._deep, 1e-30)[:, None]
        raw = lambda x: np.ascontiguousarray(np.float32(x) + 0.).view("V12").reshape(-1)
        met = np.isin(raw(self._bit[ends, 3:6]), raw(meets[:, :3])) if len(meets) else np.zeros(len(ends), bool)
        w *= np.where(met[run][:, None], .5 + .5 * _soft(np.clip(left / 1.4, 0, 1)), _soft(np.clip(left / 2.5, 0, 1)) ** .7)
        return w * (1 + .5 * noise(np.stack([a, b], 1).astype(np.float32), self.deep * 1.1, 2, seed=self._seed + 41))

    def _rounded(self):
        """Each piece of a crack as four on a round way through its ends: seen near the pieces were straight, and each of one width."""
        if self._round is None:
            a, b = self._bit[:, :3].astype(np.float64), self._bit[:, 3:6].astype(np.float64)
            before, after = a * 2 - b, b * 2 - a
            k = self._goes
            after[k], before[k + 1] = b[k + 1], a[k]
            k, q = self._both
            before[k], before[q] = b[q], b[k]
            unit = lambda x: x / np.maximum(np.linalg.norm(x, axis=1, keepdims=True), 1e-300)
            long_ = np.linalg.norm(b - a, axis=1, keepdims=True)
            s, e = unit(b - before) * long_, unit(after - a) * long_
            at = lambda t: (2 * t ** 3 - 3 * t ** 2 + 1) * a + (t ** 3 - 2 * t ** 2 + t) * s + (3 * t ** 2 - 2 * t ** 3) * b + (t ** 3 - t ** 2) * e
            p = np.stack([at(t / 4) for t in range(5)], 1)
            bit = np.concatenate([p[:, :4], p[:, 1:], np.repeat(self._bit[:, None, 6:].astype(np.float64), 4, 1)], 2).reshape(-1, 9).astype(np.float32)
            t = _f64([.125, .375, .625, .875])
            self._round = bit, (self._ends[:, :1] * (1 - t) + self._ends[:, 1:] * t).reshape(-1).astype(np.float32)
        return self._round

    def __repr__(self):
        a = np.sort(self.area)
        return f"crackle: {self.cracks} cracks, {self.plates} plates" + (f", half of them {np.sqrt(np.median(a)) * 1e3:.2g} mm wide or less" if len(a) else "")

    def __call__(self, p, n=None, pixel=None):
        p = _places("crackle", p)
        if n is not None:
            n = _numbers("crackle", "n", n, np.float32)
            if n.shape != p.shape:
                raise Wrong(f"crackle: n is {n.shape}, and p {p.shape}: one way for each place")
            n = np.ascontiguousarray(n)
        if pixel is None:
            q = p.reshape(-1, 3)
            i = np.linspace(0, max(len(q) - 2, 0), min(len(q), 8192)).astype(np.int64)
            step = np.linalg.norm(q[np.minimum(i + 1, len(q) - 1)].astype(np.float64) - q[i], axis=1)
            step = step[step > 0]
            pixel = min(float(np.median(step)), self.deep) if len(step) else self.deep * .1
            if len(q) > 4096 and self.deep * 2 < 3 * pixel:
                _say(f"crackle: its plates are some {self.deep * 2 * 1e3:.2g} mm wide, and your pixels {pixel * 1e3:.2g} mm: that is noise and no cracks; a thicker layer, or finer pixels")
        near = len(self._bit) and self.deep * .4 > 5 * pixel
        bit, wide = self._rounded() if near else (self._bit, self._wide)
        age, side = (np.repeat(x, 4, 0) if near else x for x in (self._age, self._side))
        half = wide / 2
        bits = _CracksAt(bit.ctypes.data, age.ctypes.data, len(bit), self._site.ctypes.data, len(self._site), self.deep, self._apart, half.ctypes.data)
        room = np.empty(_sums()[0].sums_cracks_room(ctypes.c_size_t(len(bit)), ctypes.c_size_t(len(self._site))) // 4 + 1, np.uint32)
        far, which, site, loose, seen = _summed("crackle", p, [np.float32, np.int32, np.int32, np.float32, np.int32], lambda of, at, _, *o: of.sums_cracks(at, _c(n), ctypes.byref(bits), _c(room), *o), wide=(3,))
        del room
        on = which >= 0
        if len(bit):
            j, i = np.where(on, which >> 1, 0), np.where(on, seen, 0)
            thick = np.where(on, (np.repeat(self._deep, 4) if near else self._deep)[i], self.deep).astype(np.float32) / 2.5
            wide, age, plate = np.where(on, wide[i], 0).astype(np.float32), np.where(on, age[i], 0).astype(np.float32), np.where(on, side[j, which & 1], -1)
        else:
            wide, age, plate = (np.zeros(far.shape, k) for k in (np.float32, np.float32, np.int64))
            plate[...], thick = -1, np.full(far.shape, self.deep / 2.5, np.float32)
        off = ~on & (site >= 0)
        plate[off] = self._plate[site[off]]
        # Its edges crumble: no crack is a ribbon.
        by = np.flatnonzero((on & (far < 1.6 * wide + pixel)).reshape(-1))
        q, w, d = p.reshape(-1, 3)[by], wide.reshape(-1)[by], far.reshape(-1)[by].astype(np.float32)
        d += w * sum((k * noise(q, size, 2, seed=self._seed + 43 + j) for j, (k, size) in enumerate(((.3, self.deep * .4), (.1, self.deep * .12))) if size > 3 * pixel), np.zeros(len(q), np.float32))
        far = far.copy()
        far.reshape(-1)[by] = np.maximum(d, 0)
        line = np.clip(np.minimum(far + pixel / 2, wide / 2) - np.maximum(far - pixel / 2, -wide / 2), 0, None) / pixel
        dice = np.where(plate >= 0, self._dice[plate], .5).astype(np.float32)
        # A rim lifts where it is free, most where cracks meet; a small plate by less, for it has let go of less.
        size = np.sqrt(np.append(self.area, 0))[plate]
        lift = (self.curl * self.deep / 2.5 * (.4 + 1.2 * dice) * np.minimum(size / self.deep, 1.2) * 1.45 * (loose := loose ** 1.5) / (1 + .45 * loose)).astype(np.float32)
        lost = self._gone[plate]
        if len(self._meets[0]):
            x, r = self._meets
            i = _Near(x)(p)
            q = p - x[i]
            # A corner breaks off across, towards the middle of its plate; one plate in two.
            way = self._mid[plate] - x[i]
            way /= np.maximum(np.linalg.norm(way, axis=-1, keepdims=True), 1e-12)
            lost |= ((q * way).sum(-1) < r[i] * (1 + .3 * noise(p, self.deep * .4, 2, seed=self._seed + 31))) & (np.linalg.norm(q, axis=-1) < 2.5 * r[i]) & on & ((dice * 97 + i * .618) % 1 < .5)
        # All of its relief. Down in it walls that round over into a floor, as deep as it is wide and no deeper than the layer; one of few pixels is drawn wider and as much shallower, or its walls are a row of beads.
        # Beside it a worn shoulder, and the rim turned up, most at its very edge.
        half = np.maximum(wide / 2, 1.5 * pixel)
        edge = np.maximum(far - wide / 2, 0)
        down = np.minimum(thick, .8 * wide) * np.minimum(1, wide / (3 * pixel)) * _soft(np.clip(1.35 * (1 - far / half), 0, 1))
        worn = np.maximum(np.minimum(.4 * wide, .35 * thick), 2 * pixel)
        lift *= (1 - .3 * np.exp(-edge / np.maximum(.25 * thick, pixel))) + .35 * np.minimum(1, .06 * thick / pixel) * np.exp(-edge / np.maximum(.3 * thick, 2 * pixel))
        high = np.where(on, lift * np.clip((far - .3 * wide) / np.maximum(.4 * wide, 2 * pixel), 0, 1) - down - .22 * np.minimum(wide, thick) * np.clip(1 - edge / worn, 0, 1) ** 2 * (far > wide / 2), 0).astype(np.float32)
        dark = (line * (.3 + .7 * _soft(np.clip(1.5 * (1 - far / half), 0, 1)))).astype(np.float32)
        lift[lost] = 0
        line[lost] = 0
        dark[lost] = 0
        high[lost] = -thick[lost]
        return _Cracked(far=far, wide=wide, age=age, line=line.astype(np.float32), dark=dark, high=high, plate=plate.astype(np.int32), dice=dice, lift=lift, lost=lost)


class _OnMesh:
    """About how far places near a mesh are from its skin: by the nearest of its points and the way out there."""
    def __init__(self, m):
        m = m.right()
        used = np.unique(m.f)
        self.v, self.n = _f64(m.v)[used], m.point_ways()[used]
        self.of = _Near(self.v)

    def __call__(self, p):
        p = _f64(p)
        i = self.of(p)
        return ((p - self.v[i]) * self.n[i]).sum(1)


def _line_kinds(soft=0):
    """Lines on a skin: how wide all of one is, times the width one sees; and its section, over 0 what the line is, a groove or a crest, below it what stands beside it the other way.
    soft: how round a wrinkle's bottom is, a share of half its width."""
    u = np.abs(np.linspace(-1, 1, 257))
    end = 1 - _soft(np.clip((u - .8) / .2, 0, 1))
    return {"wrinkles": (3.2, (np.exp(-6.4 * (np.hypot(u, soft) - soft)) - .26 * np.exp(-1.1 * (4 * u - 2) ** 2)) * end, -.5),
            "veins": (2.2, np.exp(-(2.2 * u) ** 2) * end, .4),
            "scars": (2.6, (1 - _soft(np.clip((2.6 * u - .5) / .9, 0, 1)) - .3 * np.exp(-9 * (2.6 * u - 1.55) ** 2)) * end, -.3)}


class carve:
    """Relief drawn on a form of yours, line by line: c = ra.carve(f), then c.wrinkles(lines, wide), c.veins(..), c.scars(..): lines on a skin, as they are also by themselves, ra.wrinkles(f, lines, wide);
    c.high(p), c.mask(p, "veins") for pictures. And strokes that cover each other, locks, straps, ornament, c = ra.carve(f, lo, hi); c.stroke(..); c.stroke(..); then c is a field as f is, for surface() and seen(), and c.high(p) how far
    it stands out at places p, metres: for the picture of what is finer than the mesh, low.dented(c.high(maps["p"])). ra.carve(c, lo, hi) draws on what is drawn.
    ra.carve(): on nothing: of flat places (.., 2), or with up= of your own."""
    def __init__(self, f=None, lo=None, hi=None):
        if f is not None and not callable(f) and not isinstance(f, Mesh):
            raise Wrong("carve: f is a function of places, as surface() takes it, or a Mesh, not " + type(f).__name__)
        self.f, self.lo, self.hi = _OnMesh(f) if isinstance(f, Mesh) else f, *(None if x is None else _f64(x) for x in (lo, hi))
        self._new, self._laid, self._pieces, self._all = [], [], [], None
        self._soft = None
        self._of, self._flows = [], 0                                           # of each stroke: which lines run into it, over 0, and what it was called

    def wrinkles(self, lines, wide, high=None, mirror=False, taper=.3, uneven=.3):
        """Wrinkles, folds, creases: grooves with a roll along either side, where you draw them. lines: one or a list, each a few points (k, 3) on or near the skin, or (k, 2), x and z from the
        front; smooth between them and pulled onto the skin. wide: metres from roll to roll; high: how deep, half of that if left out, below 0 a ridge. One number, one a line, or for each line one a
        point. Where you give one number a line thins out to both ends, over taper= of its length, and one that begins or ends on a line before it in the list is its branch: it grows out of
        that, .7 as wide. The lines of a call run into each other where they cross; calls add up. mirror=True: and at -x.
        uneven: how much they stray and swell on their way, as nothing living is drawn with a ruler: 0 not at all, 1 much. Lines side by side stray alike."""
        return self._lines("wrinkles", lines, wide, high, mirror, taper, uneven)
    folds = wrinkles

    def veins(self, lines, wide, high=None, mirror=False, taper=.3, uneven=.3):
        """Veins, sinews, welts: round and raised, all else as wrinkles(). A tree is its trunk and then the branches, each from a point of the trunk or of a branch before it. high: .4 of wide if left out."""
        return self._lines("veins", lines, wide, high, mirror, taper, uneven)

    def scars(self, lines, wide, high=None, mirror=False, taper=.3, uneven=.3):
        """Scars, cuts, claw marks: a flat floor between low lips, all else as wrinkles(). high: how deep, .3 of wide if left out; below 0 it stands out, as a scar that grew too much."""
        return self._lines("scars", lines, wide, high, mirror, taper, uneven)

    def _lines(self, kind, lines, wide, high, mirror, taper, uneven):
        span, section, usual = _line_kinds()[kind]
        many = isinstance(lines, (list, tuple)) and len(lines) and np.ndim(lines[0]) == 2 or isinstance(lines, np.ndarray) and lines.ndim == 3
        lines = [_numbers(kind, f"line {i}", x) for i, x in enumerate(lines if many else [lines])]
        if not (np.ndim(taper) == 0 and 0 <= taper <= .5):
            raise Wrong(f"{kind}: taper is {taper!r}, and it is 0 to .5, the share of a line in which it thins out to each end")
        if not (np.ndim(uneven) == 0 and 0 <= uneven <= 2):
            raise Wrong(f"{kind}: uneven is {uneven!r}, and it is 0, as drawn, to 1, much")

        def each(name, x):
            try:
                if np.ndim(x) == 0:
                    return [(float(x), False)] * len(lines)
                x = [x] if not many else list(x)
                if len(x) == len(lines):
                    return [(float(y), True) if np.ndim(y) == 0 else (_numbers(kind, name, y), True) for y in x]
            except (TypeError, ValueError):
                pass
            raise Wrong(f"{kind}: {name} is one number, one for each of the {len(lines)} lines, or for each line one a point")
        wides, highs = each("wide", wide), each("high", high) if high is not None else [(None, False)] * len(lines)
        if kind == "wrinkles" and (up_ := [float(np.min(h)) for h, _ in highs if h is not None]) and min(up_) < 0:
            _shown({"wrong": [f"wrinkles: high={min(up_):.2g} stands out as a ridge, {-min(up_) * 1e3:.2g} mm high: below 0 is no depth here. Fix: high={-min(up_):.2g} for a groove, veins() for a ridge"]})
        drawn, self._flows = [], self._flows + 1
        low, top = np.full((len(lines), 3), np.inf), np.full((len(lines), 3), -np.inf)
        for i, (x, (w, w_), (h, h_)) in enumerate(zip(lines, wides, highs)):
            k = len(x) if x.ndim else 0
            if x.ndim != 2 or x.shape[1] not in (2, 3) or k < 2 or not (np.abs(x) <= 1e6).all() or not np.ptp(x, axis=0).max() > 1e-9:
                raise Wrong(f"{kind}: line {i} is {x.shape}, and it is (k, 3), or (k, 2) as seen from the front, two points or more, metres")
            by, n = np.ndim(w) or np.ndim(h), x.shape[1]
            h = abs(usual) * w if h is None else h
            for name, y in (("wide", w), ("high", h)):
                if np.shape(y) not in ((), (k,)) or not (np.abs(y) <= 1e6).all() or name == "wide" and (np.min(y) < 0 or not np.max(y) > 0) or np.min(y) < 0 < np.max(y):
                    raise Wrong(f"{kind}: {name} of line {i} is {y if np.ndim(y) == 0 else np.shape(y)}: metres, one number or one for each of its {k} points, wide over 0, high all over 0 or all below it")
            x = _smooth(np.c_[x, np.broadcast_to(span / 2 * w, k), np.broadcast_to(h, k)], max(.06 * span * float(np.max(w)), float(np.linalg.norm(np.diff(x, axis=0), axis=1).sum()) / 600), n)
            if uneven:
                # By where it lies and not by the line: what runs side by side, or grows out of another, goes along with it.
                q, big = x[:, :n].copy(), float(np.max(w))
                for c in range(n):
                    x[:, c] += .9 * uneven * big * noise(q, 9 * big, 2, seed=11 + c)
                for c in (0, 1):
                    x[:, n + c] *= np.clip(1 + (1.1 + .5 * c) * uneven * noise(q, 6 * big, 2, seed=21 + c), .2, 2)
            # An end that lies on a line before it grows out of that; not out of one it runs beside.
            on, share = [None, None], 1.
            for e in (0, 1):
                best, way = np.inf, _unit(x[min(len(x) - 1, 8), :n] - x[0, :n] if not e else x[-1, :n] - x[-min(len(x), 9), :n])
                q = x[-e, :n]
                for y, s in (drawn[j] for j in np.flatnonzero(((low[:i, :n] <= q) & (q <= top[:i, :n])).all(1))):
                    if y.shape[1] != x.shape[1]:
                        continue
                    j = int((d := ((y[:, :n] - q) ** 2).sum(1)).argmin())
                    near = max(y[j, n] * 2 / span, .5 * float(np.max(w)))
                    beside = abs(_unit(y[min(j + 3, len(y) - 1), :n] - y[max(j - 3, 0), :n]) @ way) > .94
                    if d[j] <= ((.15 if beside else .6) * near) ** 2 and d[j] < best:
                        best, on[e], share = d[j], y[j, :n], .7 * s if not w_ and not h_ else 1.
            if any(o is not None for o in on):
                t = _lengths(x[:, :n])[:, None]
                for o, e, a in ((on[0], 0, 1 - t), (on[1], -1, t)):
                    x[:, :n] += 0 if o is None else (o - x[e, :n]) * a ** 4
            x[:, n:] *= share
            if not by and taper and np.linalg.norm(x[0, :n] - x[-1, :n]) > 1e-9:
                t = _lengths(x[:, :n])
                t = np.minimum(t if on[0] is None else 1, 1 - t if on[1] is None else 1)
                t = np.clip(t / taper, 0, 1) ** .7
                x[:, n] *= .35 + .65 * t
                x[:, n + 1] *= np.maximum(t, 1e-3)
            x = x[np.r_[True, np.linalg.norm(np.diff(x[:, :n], axis=0), axis=1) > 1e-12]]
            wide_ = float(np.max(x[:, n]))
            drawn.append((x, share))
            low[i, :n], top[i, :n] = x[:, :n].min(0) - wide_, x[:, :n].max(0) + wide_
        for x, *_ in drawn:
            x = x.copy()
            x[:, -1] *= np.sign(usual)
            for y in (x, np.c_[-x[:, :1], x[:, 1:]])[:1 + bool(mirror and np.abs(x[:, 0]).max() > 1e-9)]:
                self._add(y, np.float32(section)[None], 0, 3, None, kind, self._flows)
        return self

    def stroke(self, line, wide, high, section=None, foot=0, on=False, up=None):
        """One stroke, or a list of lines alike. line: a few points, smooth between them, bent at one that stands twice; (k, 3) goes to the skin nearest to it, (k, 2) is x and z
        as seen from the front. wide: across, and high: out of the skin, below 0 cut into it, metres, one or one a point: 0 at an end is a point.
        section: heights from its left to its right, shares of high, or a function of u, -1 to 1: [0, 1, 0] a crest, [.7, 1, .7] flat with walls, [1, .3, 1] a hollow; left out: round.
        Rows of them, or a function of (u, t), t 0 to 1 along: it changes on its way. It lies over what was drawn before it, as a strap does; on=True: it grows out of that, and follows
        its form. foot: a groove so wide and deep along both its sides."""
        lines = line if isinstance(line, (list, tuple)) and len(line) and np.ndim(line[0]) == 2 else [line]
        for x in lines:
            x = _numbers("carve", "line", x)
            if x.ndim != 2 or x.shape[1] not in (2, 3) or len(x) < 2 or not (np.abs(x) <= 1e6).all():
                raise Wrong(f"carve: line is {x.shape}, and it is (k, 2) or (k, 3), two points or more, metres")
            k = len(x)
            w, h = (_numbers("carve", n, y) for n, y in (("wide", wide), ("high", high)))
            for n, y in (("wide", w), ("high", h)):
                if y.shape not in ((), (k,)) or not (np.abs(y) <= 1e6).all():
                    raise Wrong(f"carve: {n} is {y.shape}, and it is one number, or one for each of the {k} points of its line, metres")
            if not (w >= 0).all() or not w.max() > 0 or h.min() < 0 < h.max() or not 0 <= foot <= 1e6:
                raise Wrong(f"carve: wide is {wide!r}, high {high!r}, foot {foot!r}: wide is over 0 somewhere, high raises (over 0) or cuts (under 0) all along, foot is 0 or more", "a stroke each for what is raised and what is cut")
            x = _smooth(np.concatenate([x, np.broadcast_to(w / 2, k)[:, None], np.broadcast_to(h, k)[:, None]], 1), max(.06 * float(w.max()), float(np.linalg.norm(np.diff(x, axis=0), axis=1).sum()) / 600), x.shape[1])
            self._add(x, self._cut_of(section, 129), foot, 2 if h.min() < 0 else 1 if on else 0, up)
        return self

    def rim(self, line, at, high, up=None, much=None):
        """Along an edge, by how far from it: at=[0, .002, .003, .005], high=[.001, .001, 0, .0004] metres out at so many metres from it, straight between these, nothing past the last:
        lips, engraved lines, a hollow, side by side in one call. line: the edge, (k, 2) or (k, 3), corners as they are, its first point again at its end where it closes; or an open
        sheet, a Mesh, whose edges and ways out it takes: before plate(). much: times so high at each place, 0 to 1, a function of places (k, 3) on the line: a fold that is over a claw and not under it."""
        at, high = (np.atleast_1d(_numbers("carve", n, x)) for n, x in (("at", at), ("high", high)))
        if at.ndim != 1 or at.shape != high.shape or len(at) < 2 or not (np.diff(at) >= 0).all() or at[0] < 0 or not 0 < at[-1] <= 1e6 or not (np.abs(high) <= 1e6).all():
            raise Wrong(f"carve: at is {at.shape} and high {high.shape}: as many of each, two or more, metres, at going up from 0")
        if isinstance(line, Mesh):
            m = line.right()
            ways, lines = m.point_ways(), m._rims()
            lines, up = [_f64(m.v[k]) for k in lines], [ways[k] for k in lines]
        else:
            lines = line if isinstance(line, (list, tuple)) and len(line) and np.ndim(line[0]) == 2 else [line]
            up = [up] * len(lines)
        big = max(float(np.abs(high).max()), 1e-12)
        u = np.abs(np.linspace(-at[-1], at[-1], 2049))
        section = np.interp(u, at, high)[None] / big
        for x, n in zip(lines, up):
            x = _numbers("carve", "line", x)
            if x.ndim != 2 or x.shape[1] not in (2, 3) or len(x) < 2 or not (np.abs(x) <= 1e6).all():
                raise Wrong(f"carve: line is {x.shape}, and it is (k, 2) or (k, 3), two points or more, metres")
            on = np.r_[True, np.linalg.norm(np.diff(x, axis=0), axis=1) > 1e-12]
            n = n if n is None or np.ndim(n) != 2 else np.asarray(n)[on]
            x = x[on]
            if len(x) < 2:
                raise Wrong("carve: all points of the line lie in one place")
            share = np.ones(len(x)) if much is None else _numbers("carve", "much", much(np.float32(x)) if callable(much) else much)
            if share.shape not in ((), (len(x),)) or not ((share >= 0) & (share <= 1e3)).all():
                raise Wrong(f"carve: much is {share.shape} for {x.shape} places of the line, and it is a number for each, 0 or more")
            self._add(np.concatenate([x, np.full((len(x), 1), at[-1]), np.broadcast_to(big * share, len(x))[:, None]], 1), section, 0, 1, n)
        return self

    @staticmethod
    def _cut_of(section, many):
        """A section as rows of heights."""
        u = np.linspace(-1, 1, many)
        if section is None:
            return (1 - u * u)[None]
        if callable(section):
            try:
                two = sum(x.default is x.empty and x.kind in (0, 1) for x in inspect.signature(section).parameters.values()) > 1
            except (ValueError, TypeError):
                two = False
            section = section(*np.meshgrid(u, np.linspace(0, 1, 257))) if two else section(u)
        x = np.atleast_2d(_numbers("carve", "section", section, np.float32))
        if x.ndim != 2 or not x.size or not (np.abs(x) <= 1e6).all():
            raise Wrong(f"carve: section is {np.shape(section)}: heights from left to right, (k,), or rows of them from the line's beginning to its end, (rows, k), or a function of u, or of (u, t)")
        return x

    def _add(self, x, section, foot, way, up, kind="stroke", flow=0):
        flat = x.shape[1] == 4
        if self.lo is not None and self.hi is not None:
            for name, y in (("wide", 2 * x[:, -2]), ("high", x[:, -1])):
                _fits("carve: " + name, y, np.stack([self.lo, self.hi]), "lo to hi")
        if flat and self.f is None:
            if up is not None:
                raise Wrong("carve: up= is for lines (k, 3): flat ones have none")
        elif self.f is None and up is None:
            raise Wrong("carve: a line (k, 3) on no form says nothing of which way is out", "ra.carve(f, lo, hi), or up= the way out, (3,) or one a point of the line")
        if self._laid or self._new:
            if (self._laid[0][-2] if self._laid else self._new[0][-1]) != (flat and self.f is None):
                raise Wrong("carve: lines (k, 2) and (k, 3) on no form do not go together")
        if up is not None:
            up = _numbers("carve", "up", up)
            if up.shape != (3,) and (up.ndim != 2 or up.shape[1] != 3) or not (np.linalg.norm(up, axis=-1) > 1e-9).all():
                raise Wrong(f"carve: up is {up.shape}, and it is one way, (3,), or one for each point of the line, none of them 0")
            if up.ndim == 2:
                up = np.stack([np.interp(np.linspace(0, 1, len(x)), np.linspace(0, 1, len(up)), up[:, k]) for k in range(3)], 1)
        self._new.append((x, section, float(foot), way, up, flat and self.f is None))
        self._of.append((flow, kind))
        self._all = None

    def _on_skin(self, x, wide, far, at=None):
        """Lines one behind another, the k-th from at[k] to at[k + 1], as (k, 3) on the skin, the ways out of it there, and how far each may reach into the form: half of how thick it is, where that is little."""
        f = lambda p: np.asarray(self.f(p), np.float64)
        flat = np.isnan(x[:, 1])
        if flat.any():
            q = x[flat]
            size = 10 * float(np.ptp(q[:, [0, 2]], axis=0).max()) + float(np.abs(q[:, [0, 2]]).max())
            y0, y1 = (-size, size) if self.lo is None else (self.lo[1], self.hi[1])
            least, t, was = (y1 - y0) / 400, np.full(len(q), y0), np.full(len(q), y0)
            best, where, go = np.full(len(q), np.inf), np.full(len(q), y0), np.arange(len(q))
            for _ in range(400):
                d = f(np.stack([q[go, 0], t[go], q[go, 2]], 1))
                near = d < best[go]
                best[go], where[go] = np.where(near, d, best[go]), np.where(near, t[go], where[go])
                go, d = go[d > 0], d[d > 0]
                was[go] = t[go]
                t[go] += np.maximum(.7 * d, least)
                go = go[t[go] < y1]
                if not len(go):
                    break
            a, b, hit = was, t, best <= 0
            for _ in range(20):
                c = (a + b) / 2
                out = f(np.stack([q[:, 0], c, q[:, 2]], 1)) > 0
                a, b = np.where(out, c, a), np.where(out, b, c)
            x[flat, 1] = np.where(hit, (a + b) / 2, where)
            far[flat] = np.where(hit, np.inf, far[flat])
        e = _f64([[2 ** .5, 0, 1], [-2 ** .5, 0, 1], [0, 2 ** .5, -1], [0, -2 ** .5, -1]])        # alike to both sides, as in melt()

        def ways(p, by):
            return f((p + e[:, None] * by[:, None]).reshape(-1, 3)).reshape(4, -1).T @ e / (4 * by)[:, None]
        size = float(np.max(np.ptp(x, axis=0))) or 1.
        fine = np.maximum(.1 * wide, 1e-6 * size)
        # Down the slope to the skin; in a crease that leads to and fro, so the nearest it came is what counts.
        def down(x, fine, many=9):
            near, y = np.full(len(x), np.inf), x
            for _ in range(many):
                d = f(y)
                on = np.abs(d) < .99 * near
                near, x = np.where(on, np.abs(d), near), np.where(on[:, None], y, x)
                g = ways(y, fine)
                y = y - g * np.clip(d / np.maximum((g * g).sum(1), 1e-12), -.2 * size, .2 * size)[:, None]
            return x, near
        drawn = x
        x, near = down(x, fine)
        if at is not None:
            told = self._kept(drawn, x, near, far, fine, at, flat, down)
        reach = far
        if (far := near > far).any():
            raise Wrong(f"carve: a line does not come to the skin: nearest to {x[far.argmax()].round(4).tolist()} f is {f(x[far][:1])[0]:.3g}", "draw it nearer to the form; f says about how far the skin is")
        n = ways(x, np.maximum(.35 * wide, fine))
        n[flat] = 0, -1, 0
        n = n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
        thin = np.full(len(x), np.inf)
        for s in (2., 1.4, 1., .7, .4, .2):
            thin = np.where(f(x - n * (s * wide)[:, None]) > 0, .5 * s * wide, thin)
        if at is not None and not told:
            self._to_and_fro(drawn, x, n, reach, at, flat)
        return x, n, thin

    def _to_and_fro(self, drawn, x, n, far, at, flat):
        """Says where lines drawn off the skin come to lie on it in knots: nearest to them is now one form and now the next, with a cleft between. One that goes straight over a lip or a
        round form is longer than it was drawn too, and right; and of fine lines nobody sees it."""
        box, bad = float(np.linalg.norm(1.5 * np.ptp(x, axis=0) if self.lo is None else self.hi - self.lo)), []
        for a, b in zip(at[:-1], at[1:]):
            wide = float(far[a]) / 2
            if flat[a] or b - a < 4:
                continue

            def turns(p):
                way = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
                t = np.linspace(0, way[-1], min(max(int(way[-1] / (.6 * wide)), 2), 400) + 1)
                q, up = (np.stack([np.interp(t, way, y[:, k]) for k in range(3)], 1) for y in (p, n[a:b]))
                up, v = up[1:-1], np.diff(q, axis=0)
                u, v = (y - (y * up).sum(1)[:, None] * up for y in (v[:-1], v[1:]))
                return float(np.degrees(np.abs(np.arctan2((np.cross(u, v) * up).sum(1), (u * v).sum(1))).sum())), way[-1]
            (much, long), (was, short) = turns(x[a:b]), turns(drawn[a:b])
            if much - was < 110 or long < 1.2 * short:
                continue
            off = x[a:b] - drawn[a:b]
            aside = np.linalg.norm(off - (off * n[a:b]).sum(1)[:, None] * n[a:b], axis=1)
            if much - was > 600 or aside.max() > .8 * wide and wide > .008 * box:
                bad.append((much - was, a + int(aside.argmax())))
        if bad:
            bad = [i for _, i in sorted(bad, reverse=True)]
            far = max(np.linalg.norm(x[i] - drawn[i]) for i in bad)
            _shown({"wrong": [f"carve: {len(bad)} stroke{'s lie' if len(bad) > 1 else ' lies'} in knots: round {', '.join(str(x[i].round(3).tolist()) for i in bad[:4])}{' ..' if len(bad) > 4 else ''}. Drawn up to {far * 1000:.0f} mm off the skin, they come to lie now on one form and now on the next, with a cleft between. Fix: draw their points on the skin they are to run over, or fill the cleft first"]})

    def _kept(self, drawn, x, near, far, fine, at, flat, down):
        """A line goes on over the skin most of it lies on: where its next points found another nearer, a lid, a lip, they are led on from those before them. Into x and near."""
        step = lambda p: np.linalg.norm(np.diff(p, axis=0), axis=1)
        todo = []
        for a, b in zip(at[:-1], at[1:]):
            if flat[a] or b - a < 4:
                continue
            go, big = step(drawn[a:b]), float(far[a]) / 4
            if not (step(x[a:b]) > np.maximum(4 * go, .6 * big)).any():
                continue
            # Points a fifth of the width apart are led, those between them go along.
            way = np.r_[0, np.cumsum(go)]
            k = np.unique(np.searchsorted(way, np.linspace(0, way[-1], max(int(way[-1] / (.2 * big)), 4) + 1)).clip(0, b - a - 1)) + a
            leap = step(x[k]) > np.maximum(2.5 * step(drawn[k]), .6 * big)
            runs = np.split(np.arange(len(k)), np.flatnonzero(leap) + 1)
            best = max(runs, key=lambda r: len(r) - 2 * np.linalg.norm(x[k[r]] - drawn[k[r]], axis=1).mean() / big)
            todo.append((k, big, {1: int(best[-1]), -1: int(best[0])}, x[k].copy(), np.zeros(len(k), bool), a, b, []))
        for side in (1, -1):
            now = [[t, t[2][side], None] for t in todo]
            while now := [q for q in now if 0 <= q[1] + side < len(q[0][0])]:
                lead = []
                for q in now:
                    (k, big, _, y, *_), i, _ = q
                    j = q[1] = i + side
                    if np.linalg.norm(x[k[j]] - y[i]) > max(2.5 * np.linalg.norm(drawn[k[j]] - drawn[k[i]]), .6 * big):
                        lead.append((q, i, j))
                        q[2] = i if q[2] is None else q[2]
                    else:
                        q[2] = None
                if not lead:
                    continue
                off = np.array([q[0][3][i] - drawn[q[0][0][i]] for q, i, _ in lead])
                to, d = down(np.array([drawn[q[0][0][j]] for q, _, j in lead]) + .97 * off, np.array([fine[q[0][0][j]] for q, _, j in lead]), 6)
                for (q, i, j), p, e in zip(lead, to, d):
                    k, big, _, y, led, _, _, lost = q[0]
                    own, its = np.linalg.norm(p - drawn[k[j]]), np.linalg.norm(x[k[j]] - drawn[k[j]])
                    if e < .2 * big and own < 1.6 * its + big and np.linalg.norm(p - y[i]) < 3 * np.linalg.norm(drawn[k[j]] - drawn[k[i]]) + .1 * big:
                        y[j], led[j] = p, True
                        continue
                    # One that only falls behind stands at an edge: the line goes over that to the skin beyond, as it did.
                    for r in range(q[2] + side, j + side, side):
                        y[r], led[r] = x[k[r]], False
                    lost.append((float(np.linalg.norm(x[k[q[2] + side]] - y[q[2]])), y[q[2]], x[k[q[2] + side]]))
                    q[2] = None
        some, start = [], []
        for k, big, _, y, led, a, b, _ in todo:
            i = np.arange(a, b)
            on = np.interp(i, k, led.astype(float)) > 0
            off = np.stack([np.interp(i, k, (y - drawn[k])[:, c]) for c in range(3)], 1)
            some.append(i[on])
            start.append((drawn[a:b] + off)[on])
        if some and len(i := np.concatenate(some)):
            p, d = down(np.concatenate(start), fine[i])
            good = d < .3 * far[i] / 4
            x[i[good]], near[i[good]] = p[good], d[good]
        # Once over an edge or a groove is a stroke that goes over it; there and back is a knot.
        if lost := [l for t in todo for l in t[-1] if l[0] > 2 * t[1] and any((l[2] - l[1]) @ (o[2] - o[1]) < -.5 * l[0] * o[0] for o in t[-1])]:
            much, p, q = max(lost, key=lambda l: l[0])
            _shown({"wrong": [f"carve: a stroke leaps {much * 1000:.1f} mm from the skin at {p.round(4).tolist()} to what lies near it at {q.round(4).tolist()}, and back: a knot. Fix: draw its points on the skin it is to run over"]})
            return True
        return False

    def _ready(self):
        """All strokes as the sums take them: laid on the skin those that are new, and each on those before it."""
        if self._all is not None:
            return self._all
        with _turn_of:
            return self._all if self._all is not None else self._readied()

    def _readied(self):
        if not self._laid and not self._new:
            raise Wrong("carve: nothing is drawn yet", "c.stroke(line, wide=.002, high=.0005)")
        if self._new:
            front = [a[0].shape[1] == 4 for a in self._new]
            x = [np.insert(a[0], 1, np.nan if self.f is not None else 0., 1) if a[0].shape[1] == 4 else a[0] for a in self._new]
            if self._new[0][-1]:        # flat: the second is y, and up is z
                x = [y[:, [0, 2, 1, 3, 4]] for y in x]
            at = np.cumsum([0] + [len(y) for y in x])
            every = np.concatenate(x)
            wide = np.repeat([y[:, 3].max() for y in x], np.diff(at))
            half = np.maximum(every[:, 3], .1 * wide)
            if self.f is not None:
                p, n, thin = self._on_skin(every[:, :3].copy(), half, 4 * wide, at)
            else:
                p, n, thin = every[:, :3], np.zeros((len(every), 3)), np.full(len(every), np.inf)
                n[:, 2] = 1
            for i, a in enumerate(self._new):
                k = slice(at[i], at[i + 1])
                on, up, off = p[k], n[k], np.zeros(at[i + 1] - at[i])
                if a[4] is not None:
                    up = np.broadcast_to(a[4] / np.linalg.norm(a[4], axis=-1, keepdims=True), on.shape)
                elif self.f is not None and front[i]:
                    up = np.broadcast_to([0., -1, 0], on.shape)
                elif self.f is not None:
                    # Over a step or a crease of the form it goes on as something as wide as it is would: how high the line lies says nothing of the relief, which is told from the skin.
                    up = _evened(up, half[k], on)
                    up = up / np.maximum(np.linalg.norm(up, axis=1, keepdims=True), 1e-12)
                    to = ((_evened(on, half[k], on) - on) * up).sum(1)
                    on, off = on + up * to[:, None], np.abs(to)
                self._laid.append([on, up, every[k, 3], every[k, 4], np.zeros(len(on)), thin[k], *a[1:4], a[5], off])
        new = range(len(self._laid) - len(self._new), len(self._laid))
        self._pieces += [None] * len(new)
        self._new = []
        # How high what is under it stands along each: known once all that it can meet is. Those that meet nothing not yet known go together.
        lo, hi = (np.array([g(s[0], axis=0) + o * (s[2].max() + s[6 + 1]) for s in self._laid]) for g, o in ((np.min, -1), (np.max, 1)))
        turn = np.zeros(len(self._laid), int)
        for i in new:
            meets = np.nonzero(((lo[:i] <= hi[i]) & (hi[:i] >= lo[i])).all(1))[0]
            turn[i] = 1 + turn[meets].max() if len(meets) else 0
        turn[[i for i in new if self._laid[i][8] == 3]] = 0                     # lines on a skin lie on nothing: they add
        for t in range(1, turn.max() + 1 if len(new) else 0):
            some = [i for i in new if turn[i] == t]
            if not some:
                continue
            p = np.concatenate([self._laid[i][0] for i in some])
            many = [len(self._laid[i][0]) for i in some]
            h = self._asked(p, self._packed(max(some)), np.repeat(some, many).astype(np.uint32))[0]
            for i, h in zip(some, np.split(h, np.cumsum(many)[:-1])):
                s = self._laid[i]
                k = min(max(int(round(s[2].max() / max(np.linalg.norm(np.diff(s[0], axis=0), axis=1).mean(), 1e-12) / 2)), 1), max(len(h) // 2, 1))
                h = np.pad(h, 2 * k, mode="edge")
                h = np.lib.stride_tricks.sliding_window_view(h, 2 * k + 1).max(1)
                s[4] = np.convolve(h, np.full(2 * k + 1, 1 / (2 * k + 1)), "valid")
                self._pieces[i] = None
        self._all = self._packed(len(self._laid))
        return self._all

    def _packed(self, many):
        s = self._laid[:many]
        for i, (p, n, w, h, lift, thin, section, foot, way, _, off) in enumerate(s):
            if self._pieces[i] is not None:
                continue
            big = np.maximum(w, .3 * w.max())
            deep = np.maximum(np.minimum(2 * np.maximum(big, foot), thin), np.maximum(-1.4 * h, .05 * big))
            x = np.stack([w, h, lift, deep + off, 2 * big + foot + off + 1.5 * (np.maximum(lift, 0) + np.abs(h))], 1)
            # Where it goes on straight, and as wide and high, one piece does for many: a new one where it has turned by three degrees in any of that.
            y = np.diff(np.concatenate([p, n * w.max(), x[:, :3] * [1, .5, .5]], 1), axis=0)
            y /= np.maximum(np.linalg.norm(y[:, :3], axis=1, keepdims=True), 1e-30)
            k = np.floor(np.cumsum(np.r_[0, np.linalg.norm(np.diff(y, axis=0), axis=1)]) / .05)
            k = np.r_[True, np.diff(k) > 0, True]
            self._pieces[i] = p[k], n[k], x[k]
        points, ups, of = zip(*self._pieces[:many])
        sections = [x[6] for x in s]
        begin = np.cumsum([0] + [x.size for x in sections])
        o = dict(points=np.concatenate(points), up=np.concatenate(ups), of=np.concatenate(of).astype(np.float32), first=np.cumsum([0] + [len(x) for x in points]).astype(np.uint32),
                 way=np.uint8([x[8] for x in s]), flow=np.uint32([x[0] for x in self._of[:many]]), foot=np.float32([x[7] for x in s]), section=np.concatenate([x.reshape(-1) for x in sections]).astype(np.float32), start=begin[:-1].astype(np.uint32),
                 rows=np.uint32([len(x) for x in sections]), columns=np.uint32([x.shape[1] for x in sections]))
        return {k: np.ascontiguousarray(v, np.float64 if k in ("points", "up") else None) for k, v in o.items()}

    @staticmethod
    def _asked(p, o, below=None, where=False):
        of = _Relief(lines=len(o["way"]), **{k: v.ctypes.data for k, v in o.items()})
        return _summed("carve", p, [np.float32] + [np.int32, np.float32, np.float32] * where, lambda lib, at, room, d, *w: lib.sums_relief(at, ctypes.byref(of), _c(below), room, d, *(w or (None,) * 3)), room=len(o["points"]),
                       wide=(p.shape[-1],) if p.ndim and p.shape[-1] in (2, 3) else (3,))

    def high(self, p, where=False):
        """How far it stands out at places p, float32 metres, cuts below 0. where=True: high, which, along, side: the number of the last stroke there, -1 for none, metres along it, and
        -1 .. 1 from its left to its right: for scales, ribs and colours of your own within a stroke."""
        p = _places("carve", p)
        o = self._ready()
        flat = self._laid[0][-2]
        if not p.ndim or p.shape[-1] != (2 if flat else 3):
            raise Wrong(f"carve: p is {p.shape}, and what is drawn on is of places (.., {2 if flat else 3})")
        x = self._asked(p, o, where=where)
        # Asked at all points of a mesh, it is to be that mesh's own form.
        for m in list(_alive) if p.ndim == 2 else ():
            if any(y is not None and np.shape(y) == p.shape and np.array_equal(np.float32(y), np.float32(p)) for y in (m.__dict__.get("v"), m.__dict__.get("at"))) and np.ndim(m.f) == 2 and len(m.f):
                self._lost(p, x[0], m)
                break
        if p.ndim == 3 and p.shape[-1] == 3 and min(p.shape[:2]) > 31:
            self._small(p, x[0])
        return tuple(x) if where else x[0]

    def mask(self, p, kind=None):
        """Where the lines are, 0 to 1 by place, float32, to colour by: in the groove of a wrinkle and not on its rolls, all over a vein, thinning out as they do. kind: "wrinkles", "veins", "scars" or
        "stroke" alone; else all of them."""
        p = _places("carve", p)
        self._ready()
        kind = "wrinkles" if kind == "folds" else kind
        on = [i for i, (_, k) in enumerate(self._of) if kind in (None, k)]
        if not on:
            raise Wrong(f"mask: no {kind} are drawn here", "one of " + ", ".join(sorted({k for _, k in self._of})))
        sections = []
        for i in on:
            x = self._laid[i][6]
            x = np.maximum(x * np.sign(x.flat[np.abs(x).argmax()] or 1), 0)
            sections.append(np.float32((x / max(float(x.max()), 1e-30)) ** .6))           # seen, a groove is dark further up its sides than it is deep
        of = [self._pieces[i][2].copy() for i in on]
        for x in of:
            x[:, 1], x[:, 2] = np.abs(x[:, 1]) / max(float(np.abs(x[:, 1]).max()), 1e-30), 0
        begin = np.cumsum([0] + [x.size for x in sections])
        o = dict(points=np.concatenate([self._pieces[i][0] for i in on]), up=np.concatenate([self._pieces[i][1] for i in on]), of=np.float32(np.concatenate(of)),
                 first=np.uint32(np.cumsum([0] + [len(x) for x in of])), way=np.full(len(on), 3, np.uint8), flow=np.ones(len(on), np.uint32), foot=np.zeros(len(on), np.float32),
                 section=np.concatenate([x.reshape(-1) for x in sections]), start=np.uint32(begin[:-1]), rows=np.uint32([len(x) for x in sections]), columns=np.uint32([x.shape[1] for x in sections]))
        return np.minimum(self._asked(p, {k: np.ascontiguousarray(v) for k, v in o.items()})[0], 1)

    def _small(self, p, h):
        """Says which lines are finer than the pixels of a picture of places: of those nothing is left in it."""
        on = np.flatnonzero((h[:, :-1] != 0) & (h[:, 1:] != 0))
        if len(on) < 50:
            return
        on = on[np.linspace(0, len(on) - 1, min(len(on), 60000)).astype(np.int64)]
        i, j = np.divmod(on, h.shape[1] - 1)
        q = p[i, j]
        step = np.linalg.norm(_f64(p[i, j + 1]) - q, axis=1)
        which = self._asked(q, self._all, where=True)[1]
        good = (which >= 0) & (step > 0)
        which, step, few = which[good], step[good], []
        order = np.argsort(which, kind="stable")
        which, step = which[order], step[order]
        for a, b in zip(*(np.r_[0, k, len(which)][s] for k in [np.flatnonzero(np.diff(which)) + 1] for s in (slice(None, -1), slice(1, None)))):
            if b - a < 12:
                continue
            s, px = self._laid[which[a]], float(np.median(step[a:b]))
            fine = [v - u for u, v, x in self._bumps(s[6])]
            if fine and (size := min(fine) * float(np.median(s[2]))) < .9 * px:
                few.append((size / px, size, px, int(which[a])))
        if few:
            _, size, px, k = min(few)
            _shown({"wrong": [f"carve: {len(few)} of {len(self._laid)} lines are finer than this picture's pixels: {size * 1e3:.2g} mm across, half way down, on pixels of {px * 1e3:.2g} mm, as the one round "
                              f"{self._laid[k][0][len(self._laid[k][0]) // 2].round(3).tolist()}: next to nothing of them is left. Fix: wider by {1.6 * px / size:.2g}, or a larger picture, or more of it there, unwrap(dense=)"]})

    @staticmethod
    def _bumps(section):
        """The humps and hollows of a section: from where to where each is over half as high as it stands out of what is beside it, -1 to 1, and how high that is."""
        row, o = section[len(section) // 2].astype(np.float64), []
        x = np.r_[0, row[np.linspace(0, len(row) - 1, 257).round().astype(int)] if len(row) > 257 else np.interp(np.linspace(0, len(row) - 1, 257), np.arange(len(row)), row), 0]
        least = .3 * np.abs(x).max()
        for a in (x, -x):
            for i in np.nonzero((a[1:-1] > a[:-2]) & (a[1:-1] >= a[2:]))[0] + 1:
                left, right = np.nonzero(a[:i] > a[i])[0], np.nonzero(a[i + 1:] > a[i])[0]
                foot = max(a[left[-1] if len(left) else 0:i + 1].min(), a[i:i + 1 + (right[0] + 1 if len(right) else len(a))].min())
                if (high := a[i] - foot) > least:
                    low = a <= a[i] - high / 2
                    o.append(((np.nonzero(low[:i])[0][-1] - 128.5) / 128, (i + 1 + np.nonzero(low[i + 1:])[0][0] - 129.5) / 128, high))
        return o

    def _lost(self, p, h, m):
        """Says where a hump or hollow is finer than the triangles that are to carry it: between its points a mesh goes straight."""
        e = np.concatenate([m.f[:, [0, 1]], m.f[:, [1, 2]], m.f[:, [2, 0]]])
        e = e[e[:, 0] < e[:, 1]] if len(e) > 6 else e
        a, b = _f64(p[e[:, 0]]), _f64(p[e[:, 1]])
        long, worst = np.linalg.norm(b - a, axis=1), None
        # Of many lines only those are looked at where the triangles beside them are large for them.
        local = None
        if len(self._laid) > 12 and p.shape[-1] == 3:
            size = np.zeros(len(p))
            np.maximum.at(size, e.reshape(-1), np.repeat(long, 2))
            used = np.flatnonzero(size)
            mid = [s[0][np.linspace(0, len(s[0]) - 1, 5).astype(int)] for s in self._laid]
            local = size[used][_Near(p[used])(np.concatenate(mid))].reshape(-1, 5).max(1)
        some = range(len(self._laid))
        if local is not None:
            size = np.array([min((v - u for u, v, _ in self._bumps(s[6])), default=9) * float(np.median(s[2])) for s in self._laid]) / np.maximum(local, 1e-30)
            some = np.argsort(size)[:12]
            some = some[size[some] < 1.2]
        for i, s in ((i, self._laid[i]) for i in some):
            wide, high = float(np.median(s[2])), float(np.median(np.abs(s[3])))
            fine = [(u, v, x) for u, v, x in self._bumps(s[6]) if high * x > 0]
            if not fine:
                continue
            far = float(s[2].max()) + float(np.max(s[10]))
            near = ((np.minimum(a, b) < s[0].max(0) + far) & (np.maximum(a, b) > s[0].min(0) - far)).all(1).nonzero()[0]
            # Most meshes are finer than all of it, and that is seen at once.
            if len(near) < 4 or min(v - u for u, v, _ in fine) * wide > .75 * np.percentile(long[near], 98):
                continue
            near = near[np.linspace(0, len(near) - 1, min(len(near), 60000)).astype(np.int64)]
            t = _f64([.2, .4, .6, .8])[:, None]
            q = (a[near] * (1 - t[..., None]) + b[near] * t[..., None]).reshape(-1, p.shape[-1])
            there, which, _, side = self._asked(q, self._all, where=True)
            lost = np.abs(there - (h[e[near, 0]] * (1 - t) + h[e[near, 1]] * t).reshape(-1))
            of = np.tile(near, 4)
            for u, v, x in fine:
                on = (which == i) & (side > u) & (side < v)
                if on.sum() < 12:
                    continue
                size, step, gone = (v - u) * wide, float(np.median(long[of[on]])), float(lost[on].mean()) / (high * x)
                if size < .75 * step and gone > .35 and (worst is None or size / step < worst[0]):
                    k = of[on][np.argmax(lost[on])]
                    worst = size / step, size, step, min(gone, 1), m.v[e[k, 0]]
        if worst:
            _, size, step, gone, at = worst
            _shown({"wrong": [f"carve: relief {size * 1e3:.2g} mm across, half way up, is on triangles {step * 1e3:.2g} mm long, as round {at.round(4).tolist()}: {gone * 100:.0f} % of it is lost between their points. "
                              f"Fix: into the normal picture, low.dented(c.high(maps[\"p\"])), or triangles of {size * .4e3:.2g} mm there; ra.sheet() lays their edges along lines"]})

    def __call__(self, p):
        if self.f is None:
            raise Wrong("carve: there is no form under it: c.high(p) is how far it stands out", "ra.carve(f, lo, hi) for a field")
        if isinstance(self.f, _OnMesh):
            raise Wrong("carve: under it is a mesh, and no field", "m.v + m.point_ways() * c.high(m.v)[:, None], or low.dented(c.high(maps[\"p\"]))")
        return np.asarray(self.f(p)) - (self._asked(_places("carve", p), self._rounded(_cell))[0] if _cell and "wrinkles" in (k for _, k in self._of) else self.high(p))

    def _rounded(self, cell):
        """All strokes as surface() takes them on cells so wide: a wrinkle ends below in a keen edge, which cells cut into a row of teeth. So its bottom is as round as they can show, and as deep."""
        o = self._ready()
        if self._soft is None or self._soft[0] is not o or self._soft[1] != cell:
            section, thin = o["section"].copy(), []
            for i, (_, kind) in enumerate(self._of):
                if kind != "wrinkles":
                    continue
                k, r = int(o["start"][i]), min(1.2 * cell / max(float(np.median(self._laid[i][2])), 1e-12), .5)
                y = _line_kinds(r)["wrinkles"][1]
                wide, high = float(np.max(self._laid[i][2])) / 1.6, float(np.max(np.abs(self._laid[i][3])))
                # How far it is off between the cells' points, measured on lines of 1.4 to 6 cells, times how steep it is: below .046 a near picture shows none of it.
                line = (self._laid[i][0][len(self._laid[i][0]) // 2].round(3).tolist(), float(f"{wide:.2g}"), float(f"{high:.2g}"))
                if .11 * (1.75 * cell / wide) ** 1.5 * high / wide > .046 and wide < 2.6 * cell:
                    thin.append((wide, high, line))
                else:
                    _ragged[repr(line)] = None
                section[k:k + len(y)] = y * np.sign(section[k + len(y) // 2])
            self._soft = o, cell, {**o, "section": section}
            if thin:
                wide, high, line = min(thin, key=lambda x: x[:2])
                _ragged.setdefault(repr(line), (f"wrinkles: a line {wide * 1e3:.2g} mm wide and {high * 1e3:.2g} deep, round {line[0]}, is {wide / cell:.2g} cells of surface() wide: its "
                                                f"rolls come out ragged. Fix: wide={3 * cell:.2g}, or cell={wide / 3:.2g} and fewer() after, or finer lines into the picture: low.dented(c.high(maps[\"p\"]))", _whence()[1]))
        return self._soft[2]


def wrinkles(f, lines, wide, high=None, **more):
    """Wrinkles, folds, creases on a skin of yours, each where you draw it: carve(f).wrinkles(..), by the name one looks for. f: the whole form as a function of places, or a Mesh. What comes back is
    a field again, w, with w.high(p) metres and w.mask(p) 0 to 1 for the pictures, and w.veins(..), w.scars(..), w.wrinkles(..) add more."""
    return carve(f).wrinkles(lines, wide, high, **more)


folds = wrinkles


def veins(f, lines, wide, high=None, **more):
    """Veins under a skin of yours, a trunk and its branches: carve(f).veins(..); see wrinkles()."""
    return carve(f).veins(lines, wide, high, **more)


def scars(f, lines, wide, high=None, **more):
    """Scars in a skin of yours: carve(f).scars(..); see wrinkles()."""
    return carve(f).scars(lines, wide, high, **more)


class around:
    """Where places lie round limbs, and back: a = ra.around(lines, f); which, along, angle, far = a(p); p = a.at(along, angle).
    lines: one or a list of (k, 3) through the middle of each limb, a dict of them by name, or what ra.flesh gave, by its bones. f: the skin, a field or a Mesh: a.at() goes out to it.
    a(p): which limb is nearest, its number (a.names[which]); along, 0 to 1; angle, degrees, 0 where up points and 90 towards +x (+y for a limb that runs along x); far, metres from its line.
    a.long[which]: metres of each. a.at(along, angle, which=0, out=0): the places on the skin there, out metres off it: numbers or arrays, as many of each.
    up: (3,), or one a line: where 0 is at its beginning; from there it goes along without turning. Left out: (0, 0, 1), and the front, (0, -1, 0), for a line that begins upright.
    r: how thick each is, one a line or one a point, so that a place in a thick limb is not given to a thin one beside it."""
    def __init__(self, lines, f=None, up=None, r=0):
        self.names = None
        if isinstance(lines, flesh):
            f = lines if f is None else f
            r = [x[1][:, 0] for x in lines._bones] if np.ndim(r) == 0 and not r else r
            self.names, lines = [lines.names[x[3]] for x in lines._bones], [x[0] for x in lines._bones]
        elif isinstance(lines, dict):
            self.names, lines = list(lines), list(lines.values())
        if f is not None and not callable(f) and not isinstance(f, Mesh):
            raise Wrong("around: f is the skin, a function of places or a Mesh")
        self.f = _OnMesh(f) if isinstance(f, Mesh) else f
        one, lines, _ = _strung("around", lines, 3, 2)
        rs = _rounds(r, one, lines)
        ups = [up] * len(lines) if up is None or np.ndim(up) == 1 else list(up)
        if len(ups) != len(lines) or any(u is not None and (np.shape(u) != (3,) or not np.linalg.norm(u) > 1e-9) for u in ups):
            raise Wrong(f"around: up is one way, (3,), or one for each of the {len(lines)} lines")
        self.lines, self.r, self.up, self.side, self.long = [], [], [], [], []
        for i, (x, r, u) in enumerate(zip(lines, rs, ups)):
            long = float(np.linalg.norm(np.diff(x, axis=0), axis=1).sum())
            if not long > 1e-9:
                raise Wrong(f"around: all points of line {i} lie in one place")
            x = _smooth(np.c_[x, r], long / 200, 3)
            x, r = x[:, :3], x[:, 3]
            t = np.gradient(x, axis=0)
            t /= np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-300)
            u = _f64((0, -1, 0) if abs(t[0, 2]) > .8 else (0, 0, 1)) if u is None else _f64(u)
            if np.linalg.norm(u - u @ t[0] * t[0]) < .1 * np.linalg.norm(u):
                raise Wrong(f"around: up runs along line {i} where that begins", "another way, square to it")
            o = []
            for a in t:
                u = u - u @ a * a
                u = u / np.linalg.norm(u)
                o.append(u)
            o = np.array(o)
            s = np.cross(t, o)
            s = s * (np.sign(s[0, 0] if abs(s[0, 0]) > .2 else s[0, 1] if abs(s[0, 1]) > .2 else s[0, 2]) or 1)
            for to, y in ((self.lines, x), (self.r, r), (self.up, o), (self.side, s), (self.long, long)):
                to.append(y)
        self.long = np.array(self.long)
        self._first = np.cumsum([0] + [len(x) for x in self.lines])
        self._at = np.concatenate([_lengths(x) for x in self.lines])
        self._all = [np.float32(np.concatenate(x)) for x in (self.lines, self.up, self.side)]
        self._mid = self._all[0].mean(0)

    def __call__(self, p):
        p = _places("around", p)
        if not p.ndim or p.shape[-1] != 3:
            raise Wrong(f"around: p is {p.shape}, and places are (n, 3)")
        _, which, at, _ = strokes(p, self.lines, r=self.r, where=True)
        i = np.minimum(at.astype(np.int32), np.diff(self._first)[which] - 2)
        t = (at - i).astype(np.float32)
        i = i + self._first[which]
        on = lambda x: x[i] + (x[i + 1] - x[i]) * t[..., None]                  # noqa: E731
        v = (p - on(self._all[0])).astype(np.float32)
        angle = np.degrees(np.arctan2(np.einsum("...i,...i", v, on(self._all[2])), np.einsum("...i,...i", v, on(self._all[1]))))
        return which, (self._at[i] * (1 - t) + self._at[i + 1] * t).astype(np.float32), angle, np.sqrt(np.einsum("...i,...i", v, v))

    def at(self, along, angle, which=0, out=0):
        along, angle, which, out = np.broadcast_arrays(*(_numbers("around", n, x) for n, x in (("along", along), ("angle", angle), ("which", which), ("out", out))))
        if self.f is None:
            raise Wrong("around: at() goes out to the skin, and there is none", "ra.around(lines, f)")
        shape = along.shape
        along, angle, which, out = (x.reshape(-1) for x in (along, angle, which, out))
        if not ((along >= 0) & (along <= 1)).all() or not ((which >= 0) & (which < len(self.lines)) & (which == np.floor(which))).all() or not np.isfinite(angle).all():
            raise Wrong(f"around: along is 0 to 1, angle degrees, and which 0 to {len(self.lines) - 1}")
        c, d = np.empty((len(along), 3)), np.empty((len(along), 3))
        for k in np.unique(which).astype(int):
            on, t = which == k, _lengths(self.lines[k])
            by = lambda x: np.stack([np.interp(along[on], t, x[:, j]) for j in range(3)], 1)     # noqa: E731, B023
            a = np.radians(angle[on])[:, None]
            c[on], d[on] = by(self.lines[k]), by(self.up[k]) * np.cos(a) + by(self.side[k]) * np.sin(a)
        d /= np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-300)
        f = lambda t, on=slice(None): _f64(self.f(c[on] + d[on] * t[:, None]))  # noqa: E731
        long = self.long[which.astype(int)]
        t, go, least = np.zeros(len(c)), np.arange(len(c)), long / 1000
        if len(c) and (x := f(t)).max() > 0:
            i = int(x.argmax())
            raise Wrong(f"around: line {int(which[i])} is not in the form at {along[i]:.3g} of its way: {c[i].round(4).tolist()} lies {x[i] * 1e3:.3g} mm out of it", "a line through the middle of the limb")
        was = t.copy()
        for _ in range(2000):
            if not len(go):
                break
            x = f(t[go], go)
            go, x = go[x <= 0], x[x <= 0]
            was[go] = t[go]
            t[go] += np.maximum(.8 * -x, least[go])
            if (bad := t[go] > 20 * long[go]).any():
                i = go[bad.argmax()]
                raise Wrong(f"around: from line {int(which[i])} at {along[i]:.3g} of its way, angle {angle[i]:.3g}, the form does not end")
        for _ in range(24):
            m = (was + t) / 2
            x = f(m) <= 0
            was, t = np.where(x, m, was), np.where(x, t, m)
        return (c + d * (t + out)[:, None]).reshape(*shape, 3)


class _Through:
    """through(): a function of places."""
    def __init__(self, f, p, share, even, far, fade):
        self.f, self.p, self.share, self.even, self.far, self.fade = f, p, share, even, far, fade

    def _smooth(self, p):
        return _summed("through", p, [np.float32], lambda of, at, room, o: of.sums_through(at, _c(self.p), _c(self.share), ctypes.c_size_t(len(self.p)), _c(self.even), o), wide=(3,))[0]

    def __call__(self, p):
        p = _places("through", p)
        if p.ndim < 1 or p.shape[-1] != 3:
            raise Wrong(f"through: p is {p.shape}, and places are (n, 3)")
        d = np.array(_numbers("through", "f", self.f(p), np.float32))
        if d.shape != p.shape[:-1]:
            raise Wrong(f"through: f gave {d.shape} for {p.shape} places, and it is to be one number each")
        # Far from the rough form it alone says what is there: the smooth one has skins of its own out there.
        on = np.abs(d) < self.far
        q, was = p[on], d[on]
        if not len(q):
            return d
        if self.fade:
            lines, reach = self.fade
            t = np.clip((strokes(q, lines) - reach) / (.8 * reach), 0, 1)
            t = t * t * (3 - 2 * t)
            some = t < 1
            new = was.copy()
            new[some] += (1 - t[some]) * (np.clip(self._smooth(q[some]), was[some] - self.far, was[some] + self.far) - was[some])
        else:
            new = np.clip(self._smooth(q), was - self.far, was + self.far)
        d[on] = new
        return d


def through(lines, f, step=.004, soft=0, mirror=False, reach=None):
    """The smoothest skin through lines of yours, a field for surface(), melt() and carve(): what you know of a living form is where its skin is (a profile, a brow, a cheekbone, the edge of a jaw,
    a round at one height), not where the middle of a ball lies that would bring it there. lines: a list or a dict by name of points (k, 3), metres; smooth between them, bent at one that stands twice;
    a single point is one too. f: a rough form of yours, balls() and strokes() melted, within a few cm: it says which side is out. step: how far apart the skin is held along the lines; what is finer
    than that is for carve(). soft: waves shorter than so many metres are evened out, one number or one a line (by name in a dict): 0, right through each. mirror=True: x and -x alike, draw the half of x > 0.
    reach=.03: f stays as it is from so far off all lines on: to bend a form that is there, a brow, a snout, a haunch. Lines that cross are led through one place, and it is said which were
    apart there and by how much: two of your numbers do not agree."""
    names = list(lines) if isinstance(lines, dict) else None
    given = list(lines.values()) if names else [lines] if isinstance(lines, np.ndarray) and lines.ndim == 2 else list(lines)
    names = [repr(n) for n in names] if names else [str(i) for i in range(len(given))]
    if not callable(f):
        raise Wrong("through: f is a rough form, a function of places as surface() takes it", "lambda p: ra.balls(p, ..)")
    if not given:
        raise Wrong("through: there is no line")
    if not (np.ndim(step) == 0 and 0 < step < 1e6) or reach is not None and not (np.ndim(reach) == 0 and reach > 0):
        raise Wrong(f"through: step is {step!r} and reach {reach!r}, metres, over 0")
    if isinstance(soft, dict):
        if odd := [n for n in soft if not isinstance(lines, dict) or n not in lines]:
            raise Wrong(f"through: soft names {odd[0]!r}, and there is no such line", f"one of {', '.join(map(str, lines))}" if isinstance(lines, dict) else "lines as a dict, by name")
        soft = [soft.get(n, 0) for n in lines] if isinstance(lines, dict) else soft
    try:
        soft = np.broadcast_to(np.asarray(soft, np.float64), len(given))
    except (TypeError, ValueError):
        raise Wrong(f"through: soft is one number, metres, or one for each of the {len(given)} lines") from None
    if not ((soft >= 0) & (soft < 1e6)).all():
        raise Wrong("through: soft is 0 or more, metres")
    L = []
    for n, x in zip(names, given):
        x = np.atleast_2d(_numbers("through", f"line {n}", x))
        if x.ndim != 2 or x.shape[1] != 3 or not len(x) or not (np.abs(x) <= 1e6).all():
            raise Wrong(f"through: line {n} is {x.shape}, and it is points (k, 3), metres")
        if mirror and x[:, 0].min() < -.25 * step:
            raise Wrong(f"through: line {n} goes to x = {x[:, 0].min():.4g}, and with mirror=True lines are of the half where x is over 0")
        L.append(_smooth(x, .25 * step, 3) if len(x) > 1 else x)
    L, off = _brought(L, names, step)
    off += _over(L, names, step, f, mirror)
    if off:
        _shown({"wrong": off})
    # ---- where the skin is held, which way each line runs there
    at, way, of = [], [], []
    for i, x in enumerate(L):
        long = np.r_[0, np.cumsum(np.linalg.norm(np.diff(x, axis=0), axis=1))]
        k = np.unique(np.searchsorted(long, np.linspace(0, long[-1], max(int(np.ceil(long[-1] / step)), 1) + 1) - 1e-12).clip(0, len(x) - 1))
        a, b = np.maximum(k - 2, 0), np.minimum(k + 2, len(x) - 1)
        at.append(x[k]), way.append(x[b] - x[a]), of.append(np.full(len(k), i))
    at, way, of = np.concatenate(at), np.concatenate(way), np.concatenate(of)
    way /= np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-300)
    if mirror:
        at[at[:, 0] < .1 * step, 0] = 0
    keep = _apart(at, .5 * step)
    at, way, of = at[keep], way[keep], of[keep]
    e = _f64([[1, 1, 1], [1, -1, -1], [-1, 1, -1], [-1, -1, 1]]) * .25 * step

    def slope(g, p):
        return _numbers("through", "f", g((p + e[:, None]).reshape(-1, 3)), np.float64).reshape(4, -1).T @ e / (.25 * step ** 2)
    rough = _numbers("through", "f", f(at), np.float64)
    far = float(1.2 * np.abs(rough).max() + 2 * step)
    n = slope(f, at)
    fade = None
    if reach is not None:
        lo, hi = at.min(0) - 2 * reach, at.max(0) + 2 * reach
        cell = max(reach / 5, float((hi - lo).max()) / 300)
        many = np.ceil((hi - lo) / cell).astype(np.int64)
        q = _skinned(_asks("through", f, lo + .5 * cell, lo + (many - .5) * cell)[1], lo, many, cell, "Body", 1, 2)[0].v
        q = q[((q > lo + .2 * reach) & (q < hi - .2 * reach)).all(1)]
        ends = L + [x * [-1, 1, 1] for x in L] if mirror else L
        d = strokes(q, ends)
        q, d = q[d > reach], d[d > reach]
        k = _apart(q, .4 * reach)
        q, d = q[k], d[k]
        # A gap with lines all round it is theirs to fill: only what goes on outward from them stays.
        out, new = np.zeros(len(q), bool), np.nonzero(d > 1.8 * reach)[0]
        while len(new):
            out[new] = True
            left = np.nonzero(~out)[0]
            new = left[strokes(q[left], list(q[new][:, None])) < .8 * reach] if len(left) else left
        fade = ends + list(q[~out][:, None]), float(reach)
        q = q[out & (d < 2.2 * reach)]
        if mirror:
            q = q[q[:, 0] > 0]
        at, way, of = np.concatenate([at, q]), np.concatenate([way, np.zeros((len(q), 3))]), np.r_[of, np.full(len(q), -1)]
        n = np.concatenate([n, slope(f, q)])
    if len(at) > (6000 if mirror else 5000):
        raise Wrong(f"through: {len(at)} points are held, and no more than {6000 if mirror else 5000} can be", f"step={step * (len(at) / 4000):.2g}, and carve() for what is finer")
    # Out is square to the line, on the side the rough form says; once the skin is there, as it says itself.
    n = n - (n * way).sum(1, keepdims=True) * way
    if mirror:
        n[at[:, 0] == 0, 0] = 0
    long = np.linalg.norm(n, axis=1)
    if not (long > 1e-6).all():
        raise Wrong(f"through: f does not say which way is out at {at[np.argmin(long)].round(4).tolist()}", "a rough form that grows outward there, about how far its skin is")
    n /= long[:, None]
    if said := _turned_over(at, way, n, of, names, rough, step):
        _shown({"wrong": [said]})
    smooth = np.r_[.0058 * np.where(of >= 0, soft[of], 0) ** 5 / step ** 2]
    for turn in range(2):
        q = np.concatenate([at, at + n * .25 * step])
        o = _Through(f, *_smoothest(q, np.r_[np.zeros(len(at)), np.full(len(at), .25 * step)], np.r_[smooth, smooth], mirror), far, fade)
        if not turn:
            g = slope(o._smooth, at)
            if mirror:
                g[at[:, 0] == 0, 0] = 0
            g /= np.maximum(np.linalg.norm(g, axis=1, keepdims=True), 1e-300)
            back = (g * n).sum(1) < 0
            n = np.where(back[:, None], n, g)
    return o


def _turned_over(at, way, n, of, names, rough, step):
    """Where out, as the rough form has it, turns to the other side from one place of a line to the next, more than the line itself turns: there the line lies past the middle of a part of that form, and
    the skin through it is turned inside out. In words, the worst of it, or None."""
    worst = None
    for i in np.unique(of[of >= 0]):
        k = np.flatnonzero(of == i)
        if len(k) < 4:
            continue
        a, b = way[k[:-1]], way[k[1:]]
        next_ = np.linalg.norm(at[k[1:]] - at[k[:-1]], axis=1) < 2.5 * step
        # Out at the one place, turned as the line turns to the other: a nose's tip is no fault.
        c, m = (a * b).sum(1), n[k[:-1]]
        x = np.cross(a, b)
        m = m * c[:, None] + np.cross(x, m) + x * ((x * m).sum(1) / np.maximum(1 + c, .1))[:, None]
        side = np.r_[0, np.cumsum(next_ & ((m * n[k[1:]]).sum(1) < 0))]
        odd = side % 2 == 1
        if not odd.any():
            continue
        if odd.sum() * 2 > len(k):
            odd = ~odd
        j = np.flatnonzero(odd)
        runs = np.split(j, np.flatnonzero(np.diff(j) > 1) + 1)
        j = k[max(runs, key=len)]
        if len(j) >= 2 and (worst is None or len(j) > worst[0]):
            worst = len(j), names[i], at[j[len(j) // 2]], float(np.abs(rough[j]).max())
    if not worst:
        return None
    many, name, x, off = worst
    return (f"through: along {many * step * 1e3:.2g} mm of line {name}, round {x.round(4).tolist()}, f says out is the other way than beside it: its own skin is {off * 1e3:.2g} mm off the line there, which lies "
            f"past the middle of a part of f. The skin turns inside out: a loose lump, a hole. Fix: bring that part of f to the line, or leave it out of f: the lines alone make it")


def _apart(p, near):
    """Which of places to keep so that none lies nearer than `near` to one before it."""
    box, keep = {}, []
    for i, (x, c) in enumerate(zip(p.tolist(), np.floor(p / near).astype(np.int64).tolist())):
        if all((x[0] - y[0]) ** 2 + (x[1] - y[1]) ** 2 + (x[2] - y[2]) ** 2 >= near * near
               for a in (-1, 0, 1) for b in (-1, 0, 1) for e in (-1, 0, 1) for y in box.get((c[0] + a, c[1] + b, c[2] + e), ())):
            box.setdefault(tuple(c), []).append(x)
            keep.append(i)
    return np.int64(keep)


def _brought(L, names, step):
    """Lines that cross nearer than a step to each other are led through one place, each half the way out of the skin or into it; and a word on those that were far apart there."""
    L, off = [x.copy() for x in L], []
    lo, hi = np.array([x.min(0) for x in L]) - step, np.array([x.max(0) for x in L]) + step
    for i in range(len(L)):
        for j in range(i + 1, len(L)):
            if (lo[i] > hi[j]).any() or (lo[j] > hi[i]).any():
                continue
            d = ((L[i][:, None] - L[j][None]) ** 2).sum(2)
            for _ in range(4):          # a round line meets another more than once
                a, b = np.unravel_index(d.argmin(), d.shape)
                if d[a, b] >= step * step:
                    break
                d[np.linalg.norm(L[i] - L[i][a], axis=1) < 4 * step] = np.inf
                u, v = (x[min(k + 2, len(x) - 1)] - x[max(k - 2, 0)] for x, k in ((L[i], a), (L[j], b)))
                out = np.cross(u, v)
                long = np.linalg.norm(out)
                if long < .4 * np.linalg.norm(u) * np.linalg.norm(v) or long < 1e-30:       # side by side, or a point alone: both as they are
                    continue
                gap = float((L[j][b] - L[i][a]) @ out / long)
                to = out / long * gap
                for x, k, way in ((L[i], a, .5), (L[j], b, -.5)):
                    t = np.clip(1 - np.linalg.norm(x - x[k], axis=1) / (3 * step), 0, 1)
                    x += way * to * (t * t * (3 - 2 * t))[:, None]
                if abs(gap) > .25 * step:
                    off.append((abs(gap), f"{names[i]} and {names[j]} by {abs(gap) * 1000:.1f} mm at {L[i][a].round(4).tolist()}"))
    off = [x for _, x in sorted(off, reverse=True)]
    return L, [f"through: lines that cross miss each other: {'; '.join(off[:5])}{f'; and {len(off) - 5} more' if len(off) > 5 else ''}. Both were led half way, which leaves a dent or a bump. Fix: the same place in both"] if off else []


def _over(L, names, step, f, mirror):
    """A word on lines that cross more than a step apart, one right over the other on the same skin: f goes on outward all the way between them, as it would not from a cheek to an ear over it."""
    off, size = [], float(np.linalg.norm(np.ptp(np.concatenate(L), axis=0)))
    for i in range(len(L)):
        for j in range(i + 1, len(L)):
            if min(len(L[i]), len(L[j])) < 5:
                continue
            d = np.maximum((L[i] ** 2).sum(1)[:, None] + (L[j] ** 2).sum(1)[None] - 2 * L[i] @ L[j].T, 0)
            a, b = np.unravel_index(d.argmin(), d.shape)
            far = float(d[a, b] ** .5)
            if not step <= far < .25 * size or any(k in (0, len(x) - 1) and not (mirror and x[k, 0] < .5 * step) and np.linalg.norm(x[0] - x[-1]) > step for x, k in ((L[i], a), (L[j], b))):
                continue
            way = (L[j][b] - L[i][a]) / far
            u, v = (x[min(k + 2, len(x) - 1)] - x[max(k - 2, 0)] for x, k in ((L[i], a), (L[j], b)))
            out = np.cross(u, v)
            if np.linalg.norm(out) < .6 * np.linalg.norm(u) * np.linalg.norm(v) or abs(out @ way) < .95 * np.linalg.norm(out):
                continue
            y = np.diff(_numbers("through", "f", f(L[i][a] + np.linspace(0, 1, 13)[:, None] * far * way), np.float64)) / (far / 12)
            if y.min() > .6 or y.max() < -.6:
                off.append((far, f"{names[i]} and {names[j]} by {far * 1000:.0f} mm at {L[i][a].round(4).tolist()}"))
    off = [x for _, x in sorted(off, reverse=True)]
    return [f"through: lines that cross lie one over the other: {'; '.join(off[:5])}{f'; and {len(off) - 5} more' if len(off) > 5 else ''}. The skin folds to hold both. Fix: the same place in both"] if off else []


def _smoothest(p, says, soft, mirror):
    """The points, their shares and the even part of the smoothest field that says `says` at p: distance cubed of each, solved for all at once."""
    middle, size = p.mean(0) * ([0, 1, 1] if mirror else 1), max(float(np.ptp(p, axis=0).max()), 1e-12)
    q = (p - middle) / size
    k = len(q)

    def cubed(a, b):
        d = np.maximum((a * a).sum(1)[:, None] + (b * b).sum(1)[None] - 2 * a @ b.T, 0)
        return d * np.sqrt(d)
    a = np.zeros((k + 4 - mirror, k + 4 - mirror))
    a[:k, :k] = cubed(q, q) + (cubed(q, q * [-1, 1, 1]) if mirror else 0)
    a[np.arange(k), np.arange(k)] += soft / size ** 3 * (np.where(q[:, 0] == 0, 2, 1) if mirror else 1)
    a[:k, k:] = np.c_[np.ones(k), q[:, 1:] if mirror else q]
    a[k:, :k] = a[:k, k:].T
    if k < 4 or np.linalg.svd(a[:k, k:] / np.sqrt(k), compute_uv=False)[-1] < 1e-3:
        raise Wrong("through: all of the lines lie in one plane, or are too few to hold a skin", "lines across them as well")
    x = np.linalg.solve(a, np.r_[says, np.zeros(4 - mirror)])
    share, even = x[:k] / size ** 3, x[k:]
    if mirror:
        even = np.r_[even[0], 0, even[1:]]
        p, share = np.concatenate([p, p * [-1, 1, 1]]), np.r_[share, share]
    even = np.r_[even[0] - even[1:] @ middle / size, even[1:] / size]
    return np.ascontiguousarray(p), np.ascontiguousarray(share), np.ascontiguousarray(even)


def curve(line, step, *more):
    """A smooth line through points (k, 2) or (k, 3), a point about every `step` metres, bent at one that stands twice: strokes() goes straight between points. more: numbers by point,
    radii, widths, one, (k,) or (k, n), brought along between them: line, r = ra.curve(line, .001, r)."""
    x = _numbers("curve", "line", line)
    more = [_numbers("curve", "more", y) for y in more]
    more = [np.full(len(x), y.reshape(())) if y.size == 1 and x.ndim == 2 else y for y in more]     # one radius is that all along
    if x.ndim != 2 or x.shape[1] not in (2, 3) or len(x) < 2 or not (np.abs(x) <= 1e6).all() or any(not y.ndim or len(y) != len(x) or y.ndim > 2 for y in more):
        raise Wrong(f"curve: line is {x.shape}" + "".join(f", {y.shape}" for y in more) + ": points (k, 2) or (k, 3), two or more, metres, and as many of all else")
    if not (step > 0 and np.linalg.norm(np.diff(x, axis=0), axis=1).sum() / step < 1e7):
        raise Wrong(f"curve: step is {step!r}: metres from one point to the next")
    wide = [1 if y.ndim == 1 else y.shape[1] for y in more]
    o = _smooth(np.concatenate([x, *(y.reshape(len(x), -1) for y in more)], 1), step, x.shape[1])
    at = np.cumsum([x.shape[1], *wide])
    return (o[:, :at[0]], *(o[:, a] if y.ndim == 1 else o[:, a:b] for y, a, b in zip(more, at, at[1:]))) if more else o


def cords(lines, r, on=(), wide=0, pin=None, slack=0, stiff=1, grip=.5, press=.05):
    """Your own rough lines as rope, cord or strap pulled tight round meshes: lashing, belt, wound grip, necklace. lines: points (k, 3), a few a turn, round the thing and not through its middle, or a list
    of them; the first point again as the last: a loop. r: half its thickness; wide: how broad a strap is, 0 a round cord; each one number, or one a line. on: the meshes it goes round.
    Each takes its shortest way, on what it lies on, straight over hollows; what you laid over stays over, and where two meet at one place the later lies over.
    pin: which of a line's points stay where they are, [0, -1] if not said, none of a loop: [0] leaves the end free to hang, a list of such one a line. An end may lie within a mesh, tucked in.
    slack: .05 a twentieth longer than tight, and it hangs. stiff: times a cord's. grip: how well it holds sideways, 0 slides. press: how far it gives where it is pressed on, a share of r.
    What comes back, by line (of one line alone its own): p (n, 3) its middle, a point every .7 r; out (n, 3) away from what it lies on; side (n, 3) across, a strap's broad side; along (n,) metres; press how hard it
    lies on, 1 / radius of its bend there; off how far its skin is from the nearest mesh or turn; on which mesh it touches, -1 none, -2 another turn. o.mesh(sides=8, mat=): all of it as a closed skin, uv in
    metres, v along; ra.solid.rope(o.p, r) is twisted. told: which line cannot be as you laid it, where and why."""
    one, lines, first = _strung("cords", lines, 3, 2)
    k = len(lines)

    def each(name, x):
        x = _numbers("cords", name, x)
        if x.shape not in ((), (k,)):
            raise Wrong(f"cords: {name} is one number, or one for each of the {k} lines, not {x.shape}")
        return np.array(np.broadcast_to(x, (k,)))
    r, wide, slack = each("r", r), each("wide", wide), each("slack", slack)
    for i, x in enumerate(lines):
        _fits(f"cords: r of line {i}", r[i], x, "the line")
    pins = [pin] * k if pin is None or not len(pin) or np.ndim(pin[0]) == 0 else list(pin)
    if len(pins) != k:
        raise Wrong(f"cords: pin is the numbers of the points that stay, [0, -1], or a list of such for each of the {k} lines, not {len(pins)}")
    stays = np.zeros(first[-1], np.uint8)
    for i, x in enumerate(pins):
        x = ([] if np.array_equal(lines[i][0], lines[i][-1]) else [0, -1]) if x is None else list(x)
        if not all(isinstance(j, (int, np.integer)) and -len(lines[i]) <= j < len(lines[i]) for j in x):
            raise Wrong(f"cords: pin of line {i} is {x}, and its {len(lines[i])} points are 0 to {len(lines[i]) - 1}, the last also -1")
        for j in x:
            stays[first[i] + j % len(lines[i])] = 1
    meshes = [on] if isinstance(on, Mesh) else list(on)
    for i, x in enumerate(lines):
        # Deep inside, there is no end to how it is pushed out: a body in centimetres, or a line through its middle.
        free = x[stays[first[i]:first[i] + len(x)] == 0]
        for m in meshes if len(free) else ():
            p = free[np.linspace(0, len(free) - 1, min(len(free), 16)).astype(np.int64)]
            if not ((p > m.v.min(0)).all(1) & (p < m.v.max(0)).all(1)).any():
                continue
            way = np.repeat(np.float32([(1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)]), len(p), 0)
            a = ask("rays", path=npz(o=np.float32(np.tile(p, (6, 1))), d=way), on=[m.copy(uv=None, n=None, c=None)])["arrays"]
            t = np.where((a["body"].reshape(-1) >= 0) & (np.einsum("ij,ij->i", a["n"], way) > 0), a["t"].reshape(-1), 0).reshape(6, -1).min(0)
            if np.median(t) > max(150 * r[i], .05):
                size = float(np.linalg.norm(np.ptp(m.v, axis=0)))
                raise Wrong(f"cords: line {i} lies {np.median(t):.3g} m deep inside of {', '.join(m.mats)}, {size:.3g} m from end to end, and a cord is {2 * r[i]:.2g} m thick", "metres: a mesh in centimetres is m.move(scale=.01)" if size > 10 else "lay it round the thing, near its skin, and not through its middle")
    a = _job("cords", [dict(at=np.concatenate(lines), first=first, pin=stays, r=r, wide=wide, slack=slack), *({"v": m.v, "f": m.f} for m in meshes)], stiff=stiff, grip=grip, press=press)
    return _Cords(a["arrays"], r, wide, one, _shown({k: a[k] for k in ("wrong",) if k in a}))


class _Cords:
    """What cords() gives back: its lines, see there, and mesh()."""
    def __init__(self, a, r, wide, one, told):
        cut = a.pop("first").reshape(-1).astype(int)[1:-1]
        for k, x in a.items():
            x = x.reshape(len(x), -1)
            x = np.split(x if x.shape[1] > 1 else x[:, 0], cut)
            if k == "on":
                x = [np.where(y == 0xffffffff, -1, np.where(y == 0xfffffffe, -2, y.astype(np.int64))) for y in x]
            setattr(self, "_" + k, x)
            setattr(self, k, x[0] if one else x)
        self.r, self.wide, self.told = r, wide, told

    def mesh(self, sides=None, mat="Cord"):
        """All lines as one closed skin with round or, of a strap, flat sections; uv in metres: u round it, 0 where it lies on, v along. Fewer rings where it is straight.
        sides: how many round it, by itself so many that no corner shows at half a metre, 8 to 16 (fewer are shaded as edges). Twisted strands: ra.solid.rope(line, r) along its line."""
        V, F, U, N = [], [], [], []
        many = 0
        for p, out, side, along, r, wide in zip(self._p, self._out, self._side, self._along, self.r, self.wide):
            near = np.clip(.0003, .02 * r, .06 * r)                  # metres it may be off: half a pixel of a screen half a metre away
            round_ = sides or int(np.clip(np.ceil(np.pi / np.arccos(1 - min(.0003 / r, .15))), 8, 16))
            loop = np.linalg.norm(p[0] - p[-1]) < 1.5 * max(along[-1] / (len(p) - 1), 1e-12) and along[-1] > 8 * r
            keep = [0]
            while keep[-1] < len(p) - 1:
                a = keep[-1]
                b, step = a + 1, 1
                while a + step < len(p) and step <= 32:              # as far as the line between stays so near, and its frame does not turn
                    d = p[a + step] - p[a]
                    q = p[a:a + step + 1] - p[a]
                    q = q - np.outer(q @ d / max(d @ d, 1e-30), d)
                    if (q * q).sum(1).max() > near ** 2 or out[a] @ out[a + step] < .97:
                        break
                    b, step = a + step, step * 2
                keep.append(b)
            p, out, side, along = (x[keep].astype(np.float64) for x in (p, out, side, along))
            if wide > 2 * r:
                h, t = wide / 2, np.linspace(-np.pi / 2, np.pi / 2, max(round_ // 2, 3))
                c = np.r_[np.c_[h - r + r * np.cos(t), r * np.sin(t)], np.c_[-h + r - r * np.cos(t), r * np.sin(-t)]]
                w = np.r_[np.c_[np.cos(t), np.sin(t)], np.c_[-np.cos(t), np.sin(-t)]]
                c, w = np.r_[[[0, -r]], c], np.r_[[[0, -1]], w]
            else:
                t = np.arange(round_) * 2 * np.pi / round_ - np.pi / 2
                c = w = np.c_[np.cos(t), np.sin(t)]
                c = c * r
            n, k = len(p), len(c)
            v = p[:, None] + c[:, :1] * side[:, None] + c[:, 1:] * out[:, None]
            w = w[:, :1] * side[:, None] + w[:, 1:] * out[:, None]
            u = np.r_[0, np.cumsum(np.linalg.norm(np.diff(np.r_[c, c[:1]], axis=0), axis=1))]
            long_ = np.r_[along, along[-1] + np.linalg.norm(p[0] - p[-1])] if loop else along
            i, j = (x.ravel() for x in np.meshgrid(np.arange(n - (not loop)), np.arange(k), indexing="ij"))
            i2, j2 = (i + 1) % n, (j + 1) % k
            at = np.stack([i * k + j, i * k + j2, i2 * k + j2, i2 * k + j], 1)
            uv = np.stack([np.c_[u[j], long_[i]], np.c_[u[j + 1], long_[i]], np.c_[u[j + 1], long_[i + 1]], np.c_[u[j], long_[i + 1]]], 1)
            f, uv, nn = (np.concatenate([x[:, [0, 1, 2]], x[:, [0, 2, 3]]]) for x in (at, uv, w.reshape(-1, 3)[at]))
            v = v.reshape(-1, 3)
            if not loop:                                             # its two ends, each a fan
                for e, s in ((0, -1), (n - 1, 1)):
                    way = np.cross(side[e], out[e]) * s
                    a, b = e * k + np.arange(k), e * k + np.roll(np.arange(k), -1)
                    top = np.full(k, len(v))
                    v = np.concatenate([v, [p[e] + way * .3 * r]])
                    cap = np.stack([a, b, top] if s > 0 else [b, a, top], 1)
                    q = np.r_[c, np.zeros((1, 2))]
                    f = np.concatenate([f, cap])
                    uv = np.concatenate([uv, (q - q.min(0) + [0, long_[e]])[np.where(cap == len(v) - 1, k, cap - e * k)]])
                    nn = np.concatenate([nn, np.broadcast_to(way, (k, 3, 3))])
            V.append(v)
            F.append(f + many)
            U.append(uv)
            N.append(nn)
            many += len(v)
        return Mesh(np.concatenate(V), np.concatenate(F), uv=np.concatenate(U).astype(np.float32), n=np.concatenate(N).astype(np.float32), mat=mat)


def _lengths(line):
    """How far along each point of a line lies, 0 to 1."""
    t = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
    return t / max(t[-1], 1e-300)


def _rolled(y, axis, m, how):
    """`how` of the m before and behind each along an axis, as its edges go on beyond it."""
    y = np.pad(y, [(m, m) if a == axis else (0, 0) for a in range(y.ndim)], "edge")
    return how(np.lib.stride_tricks.sliding_window_view(y, 2 * m + 1, axis), -1)


def _rounded(f, n):
    """What makes of numbers by point half of each and half the mean of those its edges lead to."""
    e = np.unique(np.sort(np.concatenate([f[:, :2], f[:, 1:], f[:, ::2]]), 1), axis=0)
    e = e[e[:, 0] != e[:, 1]]
    a, b = np.r_[e[:, 0], e[:, 1]], np.r_[e[:, 1], e[:, 0]]
    b = b[np.argsort(a, kind="stable")]
    many = np.bincount(a, minlength=n)
    on = np.nonzero(many)[0]
    at, share = np.r_[0, np.cumsum(many[on])[:-1]].astype(np.intp), (.5 / many[on])[:, None]

    def rounded(x):
        o = x.copy()
        if len(on):
            o[on] = .5 * x[on] + np.add.reduceat(x[b], at, axis=0) * share.astype(x.dtype)
        return o
    return rounded, e


class _Grid(ctypes.Structure):
    _fields_ = [("many", ctypes.c_uint32 * 3), ("threads", ctypes.c_uint32), ("cell", ctypes.c_double)]


_WAYS = {"front": (0, -1, 0), "back": (0, 1, 0), "up": (0, 0, 1), "down": (0, 0, -1), "out": (1, 0, 0), "in": (-1, 0, 0)}


class flesh:
    """Bones, muscles over them, fat and a skin over all of it, from lines of yours; a field as f is, for surface(), carve(), melt(), opening(), one_skin().
    bones: {name: (line, r)}: points (k, 3) or one, r metres, one or one a point; a line alone: r by its length. With {"up": way} r is (across, over): a blade. They show where nothing lies over them.
      lift=.5: not where you drew it but so much of its thickness over what is there before it, a rib, a shoulder blade on the chest.
    on: what is soft and round, {name: (line, r)}, r as of bones or (across, over) a point, halves, z over: a chest, a belly, a tail, flowing into one another; or a field of yours.
    muscles: {name: line} or (line, (across, over)), halves of its belly, else by its length: from where it begins to where it ends. The tool finds which way is out, lays it over the bones and over those
    before it in the dict, and leaves the furrow between them. What is not muscle is filled by flesh that suits how thick the body is there: give those that make the outline, the large first.
      A point of a line is (x, y, z), or a place on a bone: "thigh .1 front", its share from the bone's first point to its last and where on its surface: front back up down out in, some of them or none;
      for bones thigh_l and thigh_r, or of six legs, it is made for each of them.
      A sheet, a broad flat muscle: [line it begins on, line it ends on], one number, half its thickness, or none: ["spine .1-.5 up", "arm .3 front"]; lines between them say how it goes.
      [line, line], (across, over): bundles side by side, fanned or not.
      A third thing is a dict of what is not as usual: belly=(.05, .85) the share of its way that is flesh, all else is tendon; ends=(.5, .25) how wide it still is where it begins and where it ends, shares
      of r; tight=.5: 0 hangs flat, 1 drawn short and full; lift=.35 how much of its thickness its middle lies over what is under it; lift=None: where you drew it, over nothing (a sinew that stands
      free); up=: you say which way is out. r by point, (k, 2): every thickness is yours.
    fed: 0 starved, 1 as a healthy animal is, 2 fat, or a function of p (n, 3): soft where the body is thick, tight over what is thin, a mouse as an elephant. Said by yourself, metres, numbers or
    functions of p, these no longer follow that, and one number for trunk and legs shows every muscle of a large trunk as a lump:
      fat: over the muscles, not over bone; slack: the skin goes straight over what is narrower than a ball of this radius;
      hide: how thick the skin is that lies on all of it: what is smaller than that under it is not seen, the large stays as it is (a number).
    step: how fine it is worked out, .012 for a first look. mirror=True: and at -x.
    o.which(p): names, and how far along: 0 to 1, for colours and hair. o.lines: where each lay down at last."""
    def __init__(self, bones=None, muscles=None, on=None, fat=None, slack=None, hide=None, step=.004, mirror=False, fed=1):
        if on is not None and not callable(on) and not isinstance(on, dict):
            raise Wrong("flesh: on is {name: (line, r)} or a field of yours, a function of places", "lambda p: ra.strokes(p, ..)")
        if not (np.ndim(step) == 0 and 0 < step < 1e6):
            raise Wrong(f"flesh: step is {step!r}, metres, over 0")
        for name, x in (("bones", bones), ("muscles", muscles)):
            if x is not None and not isinstance(x, dict):
                raise Wrong(f"flesh: {name} is a dict, each by its name", '{"shin": ([(x, y, z), ..], r)}')
        if hide is not None and not (np.ndim(hide) == 0 and 0 <= hide <= 7 * step):
            raise Wrong(f"flesh: hide is {hide!r}, metres, 0 to {7 * step:g} with step={step:g}")
        self.fed, self.fat, self.slack, self.hide, self.step, self.mirror = fed, fat, slack, hide, float(step), bool(mirror)
        self._points = {}
        self.names, self.lines, self._bones, self._over, self._soft, self._at, self._thick, self.on, self._tree = [], {}, [], [], [], {}, None, None, None
        if isinstance(on, dict):
            for name, x in on.items():
                self._keep(self._soft, name, *self._round(name, x))
            if self._soft:
                self.on = self._softly
        else:
            self.on = on
        for name, x in (bones or {}).items():
            line, r, more = self._said("bone", name, x, ("up", "lift"))
            if len(line) != 1:
                raise Wrong(f"flesh: bone {name!r} is {len(line)} lines, and it is one", "a name for each")
            self._points[name] = line[0]
            self._keep(self._bones, name, *self._bone(name, line[0], r, more))
        for name, x in (muscles or {}).items():
            new = []
            for end in self._sides(name, x):
                line, r, more = self._said("muscle", name, x, ("belly", "ends", "tight", "lift", "up"), end)
                new += [(name + end, a) for a in (self._sheet(name + end, line, r, more) if r is not None and r.ndim == 0 else [self._muscle(name + end, l, r, more) for l in line])]
            for n, a in new:
                self._keep(self._over, n, *a)
        if not self._bones and not self._over:
            raise Wrong("flesh: there is no bone and no muscle")
        self._hidden()
        self._drawn()

    def _hidden(self):
        """Says which muscles lie wholly within what was there before them, as one may that is to stay where it was drawn: those do nothing."""
        seen = {}
        for i, (line, r, up, k) in enumerate(self._over):
            p, d = line + up * r[:, 1:2], np.inf
            p = p[len(p) // 10:len(p) - len(p) // 10]
            for of in (self._bones, self._over[:i]):
                d = np.minimum(d, self._far(p, of)) if of else d
            if self.on is not None:
                d = np.minimum(d, _f64(self.on(p)))
            seen[k] = max(seen.get(k, -np.inf), float(np.max(d)))
        if bad := [(-d, k) for k, d in seen.items() if d < -.5 * self.step]:
            _shown({"wrong": [f"flesh: {', '.join(self.names[k] for _, k in sorted(bad, reverse=True)[:6])}{' ..' if len(bad) > 6 else ''} do{'es' if len(bad) == 1 else ''} nothing: it lies wholly under what was there before, "
                              f"{max(bad)[0] * 1e3:.2g} mm at the least. Fix: further out, or without lift=None: then it is laid on top"]})

    # ---- what was said
    def _fed(self, p):
        y = _numbers("flesh", "fed", self.fed(p) if callable(self.fed) else self.fed, np.float32)
        if y.shape not in ((), (len(p),)) or not ((y >= 0) & (y <= 4)).all():
            raise Wrong(f"flesh: fed gave {y.shape} for {p.shape} places, and it is 0 starved, 1, 2 fat, one number or one for each place")
        return np.broadcast_to(y, (len(p),))

    def _round(self, name, x):
        """A soft thing: its line, radii (k, 3), which way is over."""
        line, r, more = self._said("soft thing", name, x, ("up",))
        line, k = line[0], len(line[0])
        self._points[name] = line
        if r is None:
            raise Wrong(f"flesh: {name!r} of on is (line, r), metres")
        if r.shape not in ((), (2,), (3,), (k,), (k, 2), (k, 3)) or len(x[0]) != k:
            raise Wrong(f"flesh: r of {name!r} is {r.shape}, and it is one number, (across, over) or (across, over, under), or that for each of its {k} points")
        r = r[:, None] if r.shape == (k,) and (k > 3 or k == 1) or r.ndim == 1 and k == r.size else r
        r = np.broadcast_to(r, (k, r.shape[-1] if r.ndim else 1))
        r = r[:, [0, 0, 0]] if r.shape[1] == 1 else r[:, [0, 1, 1]] if r.shape[1] == 2 else r
        r = r * (.86 + .14 * np.minimum(_f64(self._fed(line)), 1))[:, None]
        if k > 2:
            line, r = curve(line, max(2.5 * self.step, float(r.min()) * .3), r)
        up = more.get("up")
        if up is None:
            t = np.abs(_f64(line[-1] - line[0]))
            up = (0, 0, 1) if t[2] <= .8 * np.linalg.norm(t) else (0, -1, 0)
        return line, np.maximum(r, 1e-6), self._ways(name, line, up)

    def _softly(self, p):
        r = [float(np.median(r)) for _, r, *_ in self._soft]
        return strokes(p, [l for l, *_ in self._soft], r=[r for _, r, *_ in self._soft], up=[u for _, _, u, _ in self._soft], melt=[.7 * x for x in r])

    def _sides(self, name, x):
        """What is to be put behind the names it speaks of: "" where they are bones as they stand, else every ending, _l, _r, that all of them have."""
        names = set()

        def seek(y):
            if isinstance(y, str):
                names.add(self._place(name, y)[0])
            elif isinstance(y, (tuple, list)):
                for z in y:
                    seek(z)
        seek(x[0] if isinstance(x, tuple) and len(x) in (2, 3) and not isinstance(x[1], str) else x)
        part = [n for n in names if n not in self._at]
        if not part:
            return [""]
        ends = [[k[len(n):] for k in self._at if k.startswith(n + "_") or k in (n + "l", n + "r")] for n in part]
        both = [e for e in ends[0] if all(e in o for o in ends)]
        if not both:
            n = next((n for n, e in zip(part, ends) if not e), part[0])
            raise Wrong(f"flesh: muscle {name!r} is on {n!r}, and there is no such bone", f"one of {', '.join(list(self._at)[:30])}")
        return both

    @staticmethod
    def _place(name, text):
        m = re.fullmatch(r"\s*(.+?)\s+(\d*\.?\d+)(?:\s*-\s*(\d*\.?\d+))?((?:\s+[a-z]+)*)\s*", text)
        ways = m.group(4).split() if m else []
        if not m or not float(m.group(2)) <= 1 or m.group(3) and not float(m.group(3)) <= 1 or any(w not in _WAYS for w in ways):
            raise Wrong(f"flesh: {name!r}: {text!r} is no place on a bone", '"thigh .1 front": a bone, a share of its way 0 to 1, or from one to another ".1-.5", and front back up down out in')
        return m.group(1), float(m.group(2)), None if m.group(3) is None else float(m.group(3)), ways

    def _stands(self, name, x, end, side):
        """Points (k, 3) of what may be a place in words, a point, or a line of them."""
        if isinstance(x, str):
            bone, a, b, ways = self._place(name, x)
            line, r, up = self._at[bone if bone in self._at else bone + end]
            t = _lengths(line)
            s = np.array([a]) if b is None else np.linspace(a, b, 9)
            at = lambda y: np.stack([np.interp(s, t, y[:, i]) for i in range(y.shape[1])], 1)          # noqa: E731
            o, r, up = at(line), at(r), at(up)
            if ways:
                way = np.sum([_f64(_WAYS[w]) * ((side if w in ("out", "in") else 1), 1, 1) for w in ways], 0)
                if not np.linalg.norm(way) > 1e-9:
                    raise Wrong(f"flesh: {name!r}: {x!r} is two ways against each other")
                way = way / np.linalg.norm(way)
                t = np.stack([np.interp(s, t, y) for y in np.gradient(line, axis=0).T], 1) if len(line) > 1 else np.zeros_like(o)
                t /= np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-300)
                w = way - (t @ way)[:, None] * t
                long = np.linalg.norm(w, axis=1, keepdims=True)
                w = np.where(long > .3, w / np.maximum(long, 1e-300), way)
                over = (w * up).sum(1)
                flat = np.sqrt(np.maximum(1 - over * over, 0))
                o = o + w * (((flat / r[:, 0]) ** 2 + (over / np.where(over > 0, r[:, 1], r[:, 2])) ** 2) ** -.5)[:, None]
            return o
        if isinstance(x, (tuple, list)) and any(isinstance(y, str) for y in x):
            return np.concatenate([self._stands(name, y, end, side) for y in x])
        return np.atleast_2d(_numbers("flesh", name, x))

    def _said(self, what, name, x, may, end=""):
        """(line, r) or (line, r, {..}), or a line alone: its lines, r or None, and the rest."""
        whole = isinstance(x, tuple) and len(x) in (2, 3) and not isinstance(x[1], str) and (len(x) == 2 or isinstance(x[2], dict)) and not (np.ndim(x[1]) == 1 and len(x[1]) == 3 and np.shape(x[0]) == (3,))
        if not whole and not isinstance(x, (list, np.ndarray)):
            raise Wrong(f"flesh: {what} {name!r} is a line, (line, r) or (line, r, {{..}})")
        line, r, more = (x[0], x[1], x[2] if len(x) == 3 else {}) if whole else (x, None, {})
        if set(more) - set(may):
            raise Wrong(f"flesh: {what} {name!r} has no {sorted(set(more) - set(may))[0]!r}", "one of " + ", ".join(may))
        if r is not None:
            r = _numbers("flesh", f"r of {what} {name!r}", r)
            if r.ndim > 2 or not r.size or not ((r >= 1e-9) & (r <= 1e6)).all():
                raise Wrong(f"flesh: r of {what} {name!r} is {r.tolist() if r.size < 9 else r.shape}: metres, over 0")
        if not isinstance(line, (np.ndarray, list, tuple)) or not len(line):
            raise Wrong(f"flesh: {what} {name!r} is {line!r}, and it is points (k, 3), metres")
        x = [self._at[n] for n in sorted({n if n in self._at else n + end for n in self._spoken(name, line)})]
        mid = sum(float(l[:, 0].mean()) for l, *_ in x)
        side = -1 if mid < -1e-6 else 1
        if isinstance(line[0], (int, float, np.number)):
            line = [line]
        if isinstance(line, np.ndarray):
            line, sheet = list(line) if line.ndim == 3 else [line], False
        else:
            parts = [self._stands(name, y, end, side) for y in line]
            sheet = what == "muscle" and (r is None or r.ndim == 0) and any(len(y) > 1 for y in parts)
            many = sheet or any(len(y) > 1 for y in parts) or not isinstance(line[0], str) and np.ndim(line[0]) == 2
            line = parts if many else [np.concatenate(parts)]
        for l in line:
            if l.ndim != 2 or l.shape[1] != 3 or not len(l) or what == "muscle" and len(l) < 2 and not sheet or not (np.abs(l) <= 1e6).all() or what == "muscle" and not sheet and not np.ptp(l, axis=0).max() > 1e-9:
                raise Wrong(f"flesh: {what} {name!r} is {l.shape}, and it is points (k, 3), metres" + (", two or more" if what == "muscle" else ""))
        if sheet and len(line) < 2:
            raise Wrong(f"flesh: muscle {name!r} is a sheet, and has one line", '[the line it begins on, the line it ends on]')
        if what == "muscle" and not sheet and (r is None or r.ndim == 0):
            # As large as muscles of that length are.
            long = float(np.mean([np.linalg.norm(np.diff(l, axis=0), axis=1).sum() for l in line]))
            thick = [float(np.median(r[:, 0])) for _, r, _ in x]
            size = .15 * long if not thick else (.15 * long) ** (1 / 3) * (1.45 * float(np.mean(thick))) ** (2 / 3)
            size = min(size, .125 * long)
            r = np.array([1, .85]) * size if r is None else np.array([1., .85]) * r
        if what == "muscle" and sheet and r is None:
            r = np.array(.045 * float(np.linalg.norm(line[0].mean(0) - line[-1].mean(0))) + 1e-9)
        if r is not None and what == "muscle":
            f = np.broadcast_to(_f64(self._fed(np.concatenate(line))), sum(map(len, line))).mean()
            r = r * (.7 + .3 * f if f < 1 else 1 + .05 * (f - 1))
        return line, r, more

    def _spoken(self, name, x):
        if isinstance(x, str):
            return [self._place(name, x)[0]]
        return [n for y in x for n in self._spoken(name, y)] if isinstance(x, (tuple, list)) else []

    def _sheet(self, name, lines, r, more):
        """A broad flat muscle from the first line to the last, in strips that lie edge over edge: none of them shows."""
        (a, b), ends, tight, lift = (more.get(n, d) for n, d in (("belly", (.0, 1)), ("ends", (.35, .35)), ("tight", .3), ("lift", .4)))
        ends = _numbers("flesh", f"ends of {name!r}", ends)
        if not (0 <= a < b <= 1 and ends.shape == (2,) and (ends > 0).all() and (ends <= 2).all() and 0 <= tight <= 1 and (lift is None or -1 <= lift <= 2)):
            raise Wrong(f"flesh: muscle {name!r}: belly is two shares of its way, ends two shares of r, over 0; tight 0 to 1; lift a share of its thickness, or None")
        r, h = float(r), self.step
        # As many points on each, the ends of one by the ends of the next they are nearer to.
        wide = max(float(np.linalg.norm(np.diff(l, axis=0), axis=1).sum()) if len(l) > 1 else 0 for l in lines)
        n = int(np.clip(np.ceil(wide / max(2 * h, 1.6 * r)), 4, 16))
        u = np.linspace(0, 1, n)
        rows = []
        for l in lines:
            if len(l) > 1:
                l = curve(l, max(wide / 60, 1e-6)) if len(l) > 2 else l
                t = _lengths(l)
                l = np.stack([np.interp(u, t, l[:, i]) for i in range(3)], 1)
                if rows and len(rows[-1]) > 1 and np.linalg.norm(rows[-1][0] - l[0]) + np.linalg.norm(rows[-1][-1] - l[-1]) > np.linalg.norm(rows[-1][0] - l[-1]) + np.linalg.norm(rows[-1][-1] - l[0]):
                    l = l[::-1]
            rows.append(np.broadcast_to(l, (n, 3)))
        rows = np.stack(rows)                                               # (along, across, 3)
        long = float(np.linalg.norm(np.diff(rows, axis=0), axis=2).sum(0).mean())
        if not long > 1e-9:
            raise Wrong(f"flesh: muscle {name!r} begins where it ends")
        k = int(np.clip(np.ceil(long / max(3 * h, 1.5 * r)), 8, 24))
        v = np.linspace(0, 1, k)
        x = list(rows.transpose(1, 0, 2))
        if len(rows) > 2:
            x = [curve(l, long / 60) if np.linalg.norm(np.diff(l, axis=0), axis=1).min() > 1e-9 else l for l in x]
        x = np.stack([np.stack([np.interp(v, _lengths(l), l[:, i]) for i in range(3)], 1) for l in x], 1)       # (k, n, 3)
        s = np.clip((v - a) / (b - a), 0, 1)
        full = np.sin(np.pi * s) ** (1.1 - .6 * tight)
        end = ends[0] + (ends[1] - ends[0]) * s
        # High in its middle and flush with what it lies on at its borders, where it dives under the skin.
        edge = _soft(np.minimum(u, 1 - u) / .3) * _soft(np.minimum(v / .25, (1 - v) / .35))[:, None]
        high = r * (1 + (lift or 0)) * (end + np.maximum(1 - end, 0) * full)[:, None] * edge - .8 * r * (1 - edge) ** 2
        thick = r * (.45 + .55 * np.clip(high / r, 0, 1)) * (.25 + .75 * _soft(np.minimum(v, 1 - v) / .15))[:, None]
        up = None
        if more.get("up") is not None:
            up = _numbers("flesh", f"up of {name!r}", more["up"])
            if up.shape != (3,) or not np.linalg.norm(up) > 1e-9:
                raise Wrong(f"flesh: up of {name!r} is {up.shape}, and it is one way, (3,)")
            up = up / np.linalg.norm(up)
        if lift is not None:
            x = self._spread(x, thick, high, up)
        # Which way is out: square to the sheet, on the side away from what it lies on.
        along, across = np.gradient(x, axis=0), np.gradient(x, axis=1)
        out = np.cross(along, across)
        size = np.linalg.norm(out, axis=2, keepdims=True)
        under = self._under(x.reshape(-1, 3), max(h, r))[1].reshape(x.shape) if up is None else np.broadcast_to(up, x.shape)
        out = np.where(size > 1e-12 * max(wide, long) ** 2, out / np.maximum(size, 1e-300), under)
        out = out * (-1 if (out * under).sum() < 0 else 1)
        half = np.maximum(.85 * np.linalg.norm(across, axis=2) * (.15 + .85 * _soft(np.minimum(v, 1 - v) / .15))[:, None], 1e-9)
        for i in range(n):
            l, w = x[:, i], np.minimum(half[:, i], 4 * max(wide, 1e-9))
            e = np.linalg.norm(np.diff(l, axis=0), axis=1)
            if not e.max() > 1e-9:
                continue
            o = out[:, i]
            if (o[1:] * o[:-1]).sum(1).min() < .5 or e.min() < .2 * e.mean():
                l, o = self._sound(l, self._ways(name, l, None, o.copy()))
            yield l, np.c_[np.maximum(w, thick[:, i]), thick[:, i], thick[:, i]], o

    def _spread(self, x, thick, high, up):
        """A sheet brought out of what is under it, evenly both ways: over a hollow it goes straight."""
        k, n = x.shape[:2]
        v = np.minimum(np.arange(k), np.arange(k)[::-1]) / (k - 1)
        hold = .25 + .75 * _soft(v / .15)[:, None]
        ease = lambda y, a, m: _rolled(y, a, m, np.mean)                     # noqa: E731
        m = max(k // 7, 1), max(n // 6, 1)
        near = 2.5 * float(thick.max())
        for _ in range(6):
            d, out = (y.reshape(k, n, *y.shape[1:]) for y in self._under(x.reshape(-1, 3), max(.5 * self.step, .3 * float(thick.max()))))
            if not np.isfinite(d).all():
                break
            push = high - thick - d
            push = np.where(push < 0, -np.minimum(-push, near) * (hold > .3), push)
            if np.abs(push).max() < .05 * self.step:
                break
            for a in (0, 1):
                push = _rolled(_rolled(push, a, m[a], np.max), a, m[a], np.min)
            way = out if up is None else np.broadcast_to(up, x.shape)
            push = way * push[..., None] * .8
            for a in (0, 1, 0, 1):
                push = ease(push, a, m[a])
            x = x + push
        return x

    def _keep(self, to, name, line, r, up):
        if name not in self.names:
            self.names.append(name)
        k = self.names.index(name)
        to.append((line, r, up, k))
        self.lines.setdefault(name, []).append(line)
        if to is not self._over:
            self._at[name] = line, r, up
        if self.mirror and np.abs(line[:, 0]).max() > 1e-9:
            to.append((line * [-1, 1, 1], r, up * [-1, 1, 1], k))

    def _bone(self, name, line, r, more):
        k, up = len(line), more.get("up")
        if r is None:
            # A bone is thicker where it meets the next.
            long = float(np.linalg.norm(np.diff(line, axis=0), axis=1).sum())
            if k < 2 or up is not None or not long > 1e-9:
                raise Wrong(f"flesh: bone {name!r} has no r, metres")
            line, t = curve(line, long / 12), np.linspace(0, 1, len(curve(line, long / 12)))
            r, k = long * (.055 + .03 * (2 * t - 1) ** 4), len(line)
        good = r.shape in ((), (1,), (k,)) if up is None else r.shape in ((2,), (k, 2))
        if not good:
            raise Wrong(f"flesh: r of bone {name!r} is {r.shape}, and it is one number or one for each of its {k} points", "{\"up\": way} for (across, over)" if r.ndim == 2 or r.shape == (2,) else None)
        r = np.broadcast_to(r[:, None] if up is None and r.ndim == 1 and k > 1 else r, (k, 2))
        if k > 2 or k > 1 and more.get("lift") is not None:
            line, r = curve(line, max(2 * self.step, float(r.min()) * .3), r)
        u = self._ways(name, line, up)
        if more.get("lift") is not None:
            if not (np.ndim(more["lift"]) == 0 and -1 <= more["lift"] <= 2):
                raise Wrong(f"flesh: lift of bone {name!r} is {more['lift']!r}, and it is a share of its thickness, -1 to 2")
            if len(line) > 1:
                line, u = self._sound(*self._laid(name, line, r, None if up is None else u, more["lift"]))
        return line, np.c_[r, r[:, 1]], u

    def _ways(self, name, line, up, out=None):
        """Which way is over at each point: `up` as said, or out of what is there, square to the line, turning evenly."""
        k = len(line)
        t = np.gradient(line, axis=0) if k > 1 else np.zeros((1, 3))
        t /= np.maximum(np.linalg.norm(t, axis=1, keepdims=True), 1e-300)
        if up is not None:
            u = _numbers("flesh", f"up of {name!r}", up)
            if u.shape != (3,) or not np.linalg.norm(u) > 1e-9:
                raise Wrong(f"flesh: up of {name!r} is {u.shape}, and it is one way, (3,)")
            u = np.broadcast_to(u / np.linalg.norm(u), (k, 3))
        else:
            u = np.zeros((k, 3)) if out is None else out
        u = u - (u * t).sum(1, keepdims=True) * t
        # Where it says nothing of a way, the nearest that does; else any that is square to the line there.
        long = np.linalg.norm(u, axis=1)
        good = np.nonzero(long > .15)[0]
        if not len(good):
            a = np.eye(3)[np.abs(t).sum(0).argmin()]
            u, good = np.broadcast_to(a, (k, 3)) - (t @ a)[:, None] * t, np.arange(k)
        u = u[good[np.abs(np.arange(k)[:, None] - good[None]).argmin(1)]]
        for _ in range(max(k // 8, 1) if up is None and k > 1 else 1):
            v = np.concatenate([u[:1], u, u[-1:]])
            u = v[:-2] + v[2:] + 2 * u if up is None and k > 1 else u.copy()
            u -= (u * t).sum(1, keepdims=True) * t
            long = np.linalg.norm(u, axis=1, keepdims=True)
            u = np.where(long > 1e-6, u / np.maximum(long, 1e-300), v[1:-1])
        for i in range(1, k):       # never turned round from one to the next
            if u[i] @ u[i - 1] < 0:
                u[i] = -u[i]
        bad = np.abs((u * t).sum(1)) > .9
        if bad.any():
            e = np.eye(3)[np.abs(t[bad]).argmin(1)]
            u[bad] = e - (e * t[bad]).sum(1, keepdims=True) * t[bad]
            u[bad] /= np.linalg.norm(u[bad], axis=1, keepdims=True)
        return u

    def _muscle(self, name, line, r, more):
        k = len(line)
        if r.shape not in ((2,), (k, 2)):
            raise Wrong(f"flesh: r of muscle {name!r} is {r.shape}, and it is (across, over), halves of its belly, or that for each of its {k} points")
        (a, b), ends, tight, lift = (more.get(n, d) for n, d in (("belly", (.05, .85)), ("ends", (.5, .25)), ("tight", .5), ("lift", .35)))
        ends = _numbers("flesh", f"ends of {name!r}", ends)
        if not (0 <= a < b <= 1 and ends.shape == (2,) and (ends > 0).all() and (ends <= 2).all() and 0 <= tight <= 1 and (lift is None or -1 <= lift <= 2)):
            raise Wrong(f"flesh: muscle {name!r}: belly is two shares of its way, (.05, .85); ends two shares of r, over 0; tight 0 to 1; lift a share of its thickness, or None")
        mine = r.ndim == 2
        long = float(np.linalg.norm(np.diff(line, axis=0), axis=1).sum())
        line, r = curve(line, max(min(2 * self.step, long / 24), long / 400), np.broadcast_to(r, (k, 2)))
        k = len(line)
        t = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
        t /= t[-1]
        if not mine:
            s = np.clip((t - a) / (b - a), 0, 1)
            full = np.sin(np.pi * s ** .74) ** (1.25 - .65 * tight)
            end = ends[0] + (ends[1] - ends[0]) * s * s * (3 - 2 * s)
            r = r * (end + np.maximum(1 - end, 0) * full)[:, None] * [1 - .1 * (tight - .5), 1 + .3 * (tight - .5)]
            # It thins out on the bone it holds on to, and ends in no ball.
            thin = np.clip(np.minimum(t, 1 - t) / .08, 0, 1)
            r = r * np.c_[np.ones(k), .45 + .55 * thin * (2 - thin)]
        up = self._ways(name, line, more["up"]) if more.get("up") is not None else None
        if lift is not None:
            line, up = self._laid(name, line, r, up, lift)
        elif up is None:
            up = self._ways(name, line, None, self._under(line, max(self.step, .5 * float(r[:, 0].max())))[1])
        line, up = self._sound(line, up)
        return line, np.c_[r, r[:, 1]], up

    def _laid(self, name, line, r, up, lift):
        """A line brought out of what is under it, or down to it, until its middle lies `lift` of its thickness over it; its ends stay about where they were said to be: they hold on to bone."""
        k = len(line)
        t = np.r_[0, np.cumsum(np.linalg.norm(np.diff(line, axis=0), axis=1))]
        long, t = t[-1], t / t[-1]
        hold = 1.4 * _soft(np.minimum(t, 1 - t) / .14) - .4            # its ends go under: no knob where it holds on
        # What hovers comes down by no more than half its width: farther off it was meant to stand free.
        e, left = max(.5 * self.step, .1 * float(r[:, 1].max())), r[:, 0].copy()
        # It bends no shorter than it is wide: over ribs it goes straight on, a sinew straight over a hollow.
        m = int(np.clip(round(max(float(r[:, 0].max()) / (long / (k - 1)), .12 * k)), 1, max(k // 3, 1)))
        share = np.hanning(2 * m + 3)[1:-1]
        many = np.convolve(np.ones(k), share, "same")[:, None]
        for _ in range(6):
            d, out = self._under(line, e)
            if not np.isfinite(d).all():
                break
            push = np.where(hold > 0, lift, 1) * r[:, 1] * hold - d
            push = np.where(push < 0, -np.minimum(-push, left) * (hold > -.38), push)
            if np.abs(push).max() < .05 * self.step:
                break
            # It lies on what stands highest under it and goes straight from there to the next: no hollow shorter than itself draws it in.
            wide = np.pad(push, 2 * m, "edge")
            wide = np.lib.stride_tricks.sliding_window_view(wide, 2 * m + 1).max(1)
            push = np.lib.stride_tricks.sliding_window_view(wide, 2 * m + 1).min(1)
            if up is None:
                out = np.stack([np.convolve(x, share, "same") for x in out.T], 1) / many
                out /= np.maximum(np.linalg.norm(out, axis=1, keepdims=True), .3)
            push = (up if up is not None else out) * push[:, None] * .8
            push = np.stack([np.convolve(x, share, "same") for x in push.T], 1) / many * np.clip(np.minimum(t, 1 - t) / .05, .5, 1)[:, None]
            left = np.maximum(left - np.linalg.norm(push, axis=1) * (d > 0), 0)
            line = line + push
        return line, self._ways(name, line, None, self._under(line, max(2 * e, .5 * float(r[:, 0].max())))[1]) if up is None else up

    @staticmethod
    def _sound(line, u):
        """A line that what lies under it has bent sharply, or whose way over was said before it moved: eased where it folds, its way over square to it again and turning evenly."""
        k = len(line)
        for left in (4, 3, 2, 1, 0):
            e = np.diff(line, axis=0)
            long = np.linalg.norm(e, axis=1, keepdims=True)
            e = e / np.maximum(long, 1e-300)
            a, b = (v - e * (v * e).sum(1, keepdims=True) for v in (u[:-1], u[1:]))
            bad = (long[:, 0] >= 1e-12) & ((np.minimum((a * a).sum(1), (b * b).sum(1)) < .04) | ((a * b).sum(1) < 0))
            if not bad.any() or k < 3:
                break
            near = np.convolve(np.r_[bad, False] | np.r_[False, bad], np.ones(5), "same")[:, None] > 0
            line = np.where(near & (np.arange(k)[:, None] % (k - 1) > 0), np.r_[line[:1], (line[:-2] + 2 * line[1:-1] + line[2:]) / 4, line[-1:]], line)
            # Carried on from the first place along the line, never turned more than the line turns.
            e = np.diff(line, axis=0)
            e = e / np.maximum(np.linalg.norm(e, axis=1, keepdims=True), 1e-300)
            u = u.copy()
            for i in range(k):
                v = u[i] if not near[i] and left else u[max(i - 1, 0)]
                t = e[max(i - 1, 0)] + e[min(i, k - 2)]
                t = t / max(np.linalg.norm(t), 1e-300)
                v = v - v @ t * t
                if np.linalg.norm(v) < .3:
                    v = np.cross(t, np.eye(3)[np.abs(t).argmin()])
                u[i] = v / np.linalg.norm(v)
                if i and u[i] @ u[i - 1] < 0:
                    u[i] = -u[i]
        return line, u

    def _under(self, p, e):
        """How far places are from what is there so far, and which way is out of it."""
        if not self._bones and not self._over and self.on is None:
            return np.full(len(p), np.inf), np.zeros((len(p), 3))
        w = np.array([[1, 1, 1], [1, -1, -1], [-1, 1, -1], [-1, -1, 1]]) * e
        # Only what is near is asked.
        lo, hi = p.min(0), p.max(0)
        far = .5 * np.linalg.norm(hi - lo) + 4 * e
        near = [[x for x in of if (np.maximum(np.maximum(x[0].min(0) - hi, lo - x[0].max(0)), 0) < far + x[1].max()).all()] for of in (self._bones, self._over)]
        # Four corners of a cube lean to one side: on the right the other four are asked, so that a right leg is as a left one, and in the middle all.
        over, mid = np.array([-1, 1, 1]), np.nonzero(np.abs(p[:, 0]) < .01 * e)[0]
        side = np.where(p[:, :1] < 0, over, 1)
        d = _f64(self._raw(np.concatenate([p, *(p + side * x for x in w), *(p[mid] + over * x for x in w)]), False, near=near if any(near) or self.on is not None else None))
        d, more = d[:5 * len(p)].reshape(5, -1), d[5 * len(p):].reshape(4, -1)
        g = side * (d[1:].T @ w) / (4 * e * e)
        g[mid] = .5 * (g[mid] + over * (more.T @ w) / (4 * e * e))
        return d[0], g / np.maximum(np.linalg.norm(g, axis=1, keepdims=True), .3)

    @staticmethod
    def _far(p, of, where=False):
        """Distances to those lines; which of them and where along it."""
        o = strokes(p, [l for l, *_ in of], r=[r for _, r, _, _ in of], up=[u for _, _, u, _ in of], where=where)
        return o[:3] if where else o

    def _by(self, x, p, name):
        y = _numbers("flesh", name, x(p) if callable(x) else x, np.float32)
        if y.shape not in ((), (len(p),)) or not ((y >= 0) & (y <= 1e6)).all():
            raise Wrong(f"flesh: {name} gave {y.shape} for {p.shape} places, and it is metres, 0 or more, one number or one for each place")
        return y

    def _raw(self, p, fat=True, parts=False, near=None):
        bones, over = near or (self._bones, self._over)
        d = np.full(len(p), np.inf, np.float32)
        more = (self._by(self.fat, p, "fat") if self.fat is not None else self._usual(p)[0]) if fat else 0
        if bones:
            d = self._far(p, bones)
            if fat and self.fat is None:          # bone is under fat only where there is much of it
                f = self._fed(p)
                d = d - .6 * more * (1 - .75 / np.maximum(f, 1) ** 2) * np.minimum(f, 1)
        if over:
            d = np.minimum(d, self._far(p, over) - more)
        if self.on is None:
            return (d, d) if parts else d
        o = _numbers("flesh", "on", self.on(p), np.float32)
        if o.shape != d.shape:
            raise Wrong(f"flesh: on gave {o.shape} for {p.shape} places, and it is to be one number each")
        o = o - more if self._soft and self.fat is None else o
        return (np.minimum(d, o), d) if parts else np.minimum(d, o)

    def _usual(self, p):
        """Of each place the fat, the ball and how thick the skin is where nobody said: by how thick the body is there, and how well it is fed."""
        if self._thick is None:
            return (np.zeros(len(p), np.float32),) * 3
        g, lo, hi, thick, low, most = self._thick
        t, b, fed = self._read(g, lo, thick, np.clip(p, lo + 1.6 * g.cell, hi - 1.6 * g.cell)), self._read(g, lo, low, np.clip(p, lo + 1.6 * g.cell, hi - 1.6 * g.cell)), self._fed(p)
        return .11 * t * fed ** 1.4 * (1 + .7 * b) + .4 * np.maximum(fed - 1, 0) * t * (t / most) ** 1.5 * (.5 + b), np.maximum(self._ball(t, fed), 1.5 * self.step), np.maximum(t * (.1 + .09 * fed + .2 * np.maximum(fed - 1, 0)), .5 * self.step)

    def _ball(self, t, fed):
        return np.maximum(t * (.35 + .85 * np.minimum(fed, 1) + .25 * np.maximum(fed - 1, 0)) / (1 + 2 * t / self._thick[5]), .04 * np.minimum(fed, 1) * self._thick[5])

    @staticmethod
    def _read(g, lo, of, p):
        o = np.zeros(len(p), np.float32)
        p = np.ascontiguousarray(p)
        if len(p):
            lib, threads = _sums()
            lib.sums_within(ctypes.byref(_At(p.ctypes.data, len(p), 3, p.dtype == np.float64, threads)), ctypes.byref(g), (ctypes.c_double * 3)(*lo), _c(of), _c(o))
        return o

    def _evened(self, g, x, wide, far):
        """A grid evened over so many metres, and what that took of the large given back: once more, and twice the first less the second."""
        of, _ = _sums()
        a, b, c = np.empty_like(x), np.empty_like(x), np.empty_like(x)
        wide, far = ctypes.c_double(min(wide / g.cell, 8)), ctypes.c_float(far)
        of.sums_evened(ctypes.byref(g), _c(x), wide, far, _c(b), _c(a))
        of.sums_evened(ctypes.byref(g), _c(a), wide, far, _c(b), _c(c))
        a *= 2
        a -= c
        return a

    def _skinned(self, g, f, ball, most):
        """A skin over what a grid holds, by a ball rolled on it; the first place that is no number, or -1."""
        of, _ = _sums()
        of.sums_skin_room.restype = ctypes.c_size_t
        o, room = np.empty_like(f), np.empty(of.sums_skin_room(ctypes.byref(g), ctypes.c_double(most)) // 4 + 16, np.float32)
        return o, of.sums_skin(ctypes.byref(g), _c(f), _c(ball), ctypes.c_uint32(1), ctypes.c_double(most), _c(room), _c(o))

    @staticmethod
    def _deep(g, c):
        """How thick a body is at each place of a grid."""
        # Round a ball within it a place is as thick as that; beside it that falls off, twice as fast as it is far.
        pool = np.pad(3 * np.where(c < .5 * g.cell, np.maximum(.3 * g.cell - c, 0), 0),   # the middle of a limb lies between two of them
                       [(0, -x % 2) for x in c.shape])
        t = pool.reshape(pool.shape[0] // 2, 2, pool.shape[1] // 2, 2, pool.shape[2] // 2, 2).max((1, 3, 5))
        fall = [(i, 2 * 2 * g.cell * np.linalg.norm(i)) for i in np.ndindex(3, 3, 3) for i in [np.array(i) - 1] if i.any()]
        for _ in range(int(min(np.ceil(t.max() / (4 * g.cell)), 40))):
            q, was = np.pad(t, 1), t
            t = t.copy()
            for i, much in fall:
                np.maximum(t, q[tuple(slice(1 + a, q.shape[k] - 1 + a) for k, a in enumerate(i))] - much, out=t)
            if (t == was).all():
                break
        t = np.repeat(np.repeat(np.repeat(t, 2, 0), 2, 1), 2, 2)[:c.shape[0], :c.shape[1], :c.shape[2]].astype(np.float32)
        of, _ = _sums()
        a, b = np.empty_like(t), np.empty_like(t)
        of.sums_evened(ctypes.byref(g), _c(t), ctypes.c_double(2.5), ctypes.c_float(1e9), _c(b), _c(a))
        return np.maximum(a, g.cell / 3)

    def _filled(self, c, lo, h):
        """From every fourth cell: how thick the body is at each place, where its underside is, and the flesh that fills what lies between the muscles."""
        n = np.array(c.shape[::-1])
        g = _Grid((ctypes.c_uint32 * 3)(*map(int, n)), _sums()[1], h)
        c = np.clip(c, -1e6, 1e6).astype(np.float32)
        # A hollow that nothing wide leads into, a chest between its ribs, is full.
        wide = min(max([1.3 * h, *(float(np.median(r)) for _, r, *_ in self._bones)]), 6 * h)
        o, bad = self._skinned(g, c - np.float32(.9 * h), np.full(c.shape, wide, np.float32), wide)
        if bad >= 0:
            return None
        free, out = o > 0, np.zeros(o.shape, bool)
        for k in range(3):
            for e in (0, -1):
                out[(slice(None),) * k + (e,)] = free[(slice(None),) * k + (e,)]
        for _ in range(40):
            was = out.sum()
            for k in range(3):
                a, b = np.moveaxis(out, k, 0), np.moveaxis(free, k, 0)
                for i in range(1, len(a)):
                    a[i] |= a[i - 1] & b[i]
                for i in range(len(a) - 2, -1, -1):
                    a[i] |= a[i + 1] & b[i]
            if out.sum() == was:
                break
        if not (out | ~free).all():
            c = np.where(free & ~out, np.minimum(-c, -.3 * h), c).astype(np.float32)
        t = self._deep(g, c)
        fed = self._fed((lo + h * np.stack(np.meshgrid(*map(np.arange, c.shape), indexing="ij")[::-1], -1)).reshape(-1, 3)).reshape(c.shape) if callable(self.fed) else self._fed(np.zeros((1, 3)))[0]
        ball = np.minimum(t * (.45 + .55 * np.minimum(fed, 1.5)), 10 * h).astype(np.float32)
        o, bad = self._skinned(g, c, ball, float(ball.max()) * 1.001)
        if bad >= 0:
            return None
        # A limb is as thick as all its muscles together.
        t = np.maximum(t, self._deep(g, o))
        a = self._evened(g, o, 1.5 * h, 1e6)
        up = np.gradient(a, h, axis=0)
        low = np.clip(-up, 0, 1).astype(np.float32)
        # Thin limbs are no more than a cell or two here: they are left as the lines say.
        deep = t * np.maximum(.17 - .155 * fed, .005) + h * np.clip(1.5 - t / (2 * h), 0, 1)
        self._thick = g, lo, lo + h * (n - 1), np.ascontiguousarray(t), np.ascontiguousarray(low), float(t.max())
        return np.ascontiguousarray((a + deep).astype(np.float32))

    def _two_sided(self, all_, p):
        """Is all that was given the same to the left and to the right?"""
        over = np.float32([-1, 1, 1])
        for l, r, *_ in all_:
            if not any(len(m) == len(l) and np.shape(q) == np.shape(r) and np.abs(m * over - l).max() < 1e-6 and np.abs(q - r).max() < 1e-6 for m, q, *_ in all_):
                return False
        p = np.float32(np.concatenate([p + d for d in np.random.default_rng(1).uniform(-.05, .05, (4, 1, 3))]))
        return all(np.allclose(x(p), x(p * over), atol=1e-5) for x in (self.on, self.fat, self.slack, self.fed) if callable(x) and x != self._softly)

    def _drawn(self):
        """All of it on a grid, and the skin over it."""
        h, all_, free = self.step, self._bones + self._over + self._soft, self.slack is None
        lo = np.min([(l - r.max(1)[:, None]).min(0) for l, r, *_ in all_], 0)
        hi = np.max([(l + r.max(1)[:, None]).max(0) for l, r, *_ in all_], 0)
        p = np.concatenate([l for l, *_ in all_])
        far = float(np.max([r.max() for _, r, *_ in all_]))
        most = 0
        if not free:
            most = float(self._by(self.slack, p, "slack").max())
            if callable(self.slack):
                # It may be wider between the lines than on them.
                e = np.stack(np.meshgrid(*(np.linspace(a, b, 24) for a, b in zip(lo, hi)), indexing="ij"), -1).reshape(-1, 3)
                most = max(most, float(self._by(self.slack, e, "slack").max()))
            most *= 1.1
            if most > 24 * h:
                raise Wrong(f"flesh: slack is {most / 1.1:.3g} m, and with step={h:g} it is {24 * h / 1.1:.3g} at most", f"step={most / 20:.2g}")
        fed = self._fed(p)
        thick = float(self._by(self.fat, p, "fat").max()) if self.fat is not None else .11 * 1.8 * far * float(fed.max()) ** 1.4 + .6 * far * max(float(fed.max()) - 1, 0)
        room = thick + (3 * most + 8 * h if not free else max(.35 * far * float(fed.max()), 8 * h) + 8 * h)
        lo, hi = lo - room, hi + room
        n = np.ceil((hi - lo) / h / 4).astype(np.int64) * 4 + 1
        if alike := self._two_sided(all_, p):
            # Left is as right, to the last cell: the middle of the grid on that of the body, and every second of its fourth cells too.
            n[0] = 8 * np.ceil((2 * max(hi[0], -lo[0]) / h / 4 - 1) / 2) + 5
            lo[0] = -.5 * h * (n[0] - 1)
        even = (lambda x: .5 * (x + x[..., ::-1])) if alike else lambda x: x                          # noqa: E731
        if np.prod(n.astype(float)) > 9e7:
            raise Wrong(f"flesh: step={h:g} makes {np.prod(n.astype(float)):.3g} cells of {(hi - lo).round(2).tolist()} m, and 9e7 can be", f"step={h * (np.prod(n.astype(float)) / 6e7) ** (1 / 3):.2g}, or a part of the body by itself, and ra.melt or one_skin()")
        # First every fourth, then all where a skin can be near.
        k = (n - 1) // 4 + 1
        axes = [lo[i] + 4 * h * np.arange(k[i]) for i in range(3)]
        z, y, x = np.meshgrid(*axes[::-1], indexing="ij")
        at = np.stack([x, y, z], -1).reshape(-1, 3)
        c = even(self._raw(at).reshape(z.shape))
        fill = self._filled(c, lo, 4 * h) if free or self.hide is None or self.fat is None else None
        if fill is not None:
            if self.fat is None:
                thick, c = 0, c - self._usual(at)[0].reshape(c.shape)
            c = np.minimum(c - thick, fill)
            if free:
                most = min(max(float(self._ball(self._thick[3], float(fed.max())).max()), 1.5 * h), 23 * h)
        low = high = c
        for a in range(3):
            i, j = (tuple(s if b == a else slice(None) for b in range(3)) for s in (slice(None, -1), slice(1, None)))
            low, high = np.minimum(low[i], low[j]), np.maximum(high[i], high[j])
        near = np.clip(1.15 * self._ball(self._thick[3], float(fed.max())), 1.5 * h, most) if free and fill is not None else np.full(c.shape, most)
        for a in range(3):
            near = np.maximum(near[tuple(slice(None, -1) if b == a else slice(None) for b in range(3))], near[tuple(slice(1, None) if b == a else slice(None) for b in range(3))])
        need = (low < 1.3 * (6.5 * h + near)) & (high > -1.3 * 5.5 * h - thick)
        f = np.repeat(np.repeat(np.repeat(c, 4, 0), 4, 1), 4, 2)[:n[2], :n[1], :n[0]].astype(np.float32)
        ball = np.zeros(f.shape, np.float32)
        on = np.nonzero(need)
        many = np.stack(on[::-1], 1) * 4
        q = np.stack(np.meshgrid(*[np.arange(4)] * 3, indexing="ij"), -1).reshape(-1, 3)[:, ::-1]
        sure = None
        if self.on is None or self._soft:
            # Every second first: between them it goes straight, but where the skin is and where two forms meet.
            half = np.ascontiguousarray(f[::2, ::2, ::2])
            for i in range(0, len(many), 1 << 17):
                at = (many[i:i + (1 << 17), None] // 2 + q[(q < 2).all(1)]).reshape(-1, 3)
                half[at[:, 2], at[:, 1], at[:, 0]] = self._raw(lo + 2 * h * at)
            kink = np.zeros(half.shape, bool)
            for a in range(3):
                i, j, k = (tuple(s if b == a else slice(None) for b in range(3)) for s in (slice(None, -2), slice(1, -1), slice(2, None)))
                kink[j] |= np.abs(half[i] + half[k] - 2 * half[j]) > 2.2 * h
            sure = np.abs(half) > 1.5 * h
            sure &= ~kink
            for a in range(3):
                i, j = (tuple(s if b == a else slice(None) for b in range(3)) for s in (slice(None, -1), slice(1, None)))
                sure[i] &= sure[j]
            f[::2, ::2, ::2] = half
            f[::2, ::2, 1::2] = .5 * (half[:, :, 1:] + half[:, :, :-1])
            f[::2, 1::2] = .5 * (f[::2, :-2:2] + f[::2, 2::2])
            f[1::2] = .5 * (f[:-2:2] + f[2::2])
        for i in range(0, len(many), 1 << 15):
            at = (many[i:i + (1 << 15), None] + q).reshape(-1, 3)
            p = lo + h * at
            to = at[:, 2], at[:, 1], at[:, 0]
            if sure is None:
                d, m = self._raw(p, True, True)
            else:
                d = m = f[to]
                ask = np.nonzero(~sure[at[:, 2] // 2, at[:, 1] // 2, at[:, 0] // 2])[0]
                if len(ask):
                    d[ask] = self._raw(p[ask])
            if fill is not None:
                d = np.minimum(d, self._read(self._thick[0], lo, fill, np.clip(p, lo + 6.4 * h, self._thick[2] - 6.4 * h)))
            f[to] = d
            b = self._usual(p)[1] if free else self._by(self.slack, p, "slack")
            # A form of yours far from all flesh keeps its own hollows: a mouth, an ear.
            s = np.clip((m - b) / np.maximum(2 * b, 1e-9), 0, 1) if self.on and not self._soft else 0
            ball[to] = np.minimum(b * (1 - s * s * (3 - 2 * s)), most)
        f, ball = (np.ascontiguousarray(even(x)) for x in (f, ball))
        g, hi_ = _Grid((ctypes.c_uint32 * 3)(*map(int, n)), _sums()[1], h), lo + h * (n - 1)
        small = 6.5 * h if free and most > 8 * h else most
        o, bad = self._skinned(g, f, np.minimum(ball, small) if small < most else ball, small)
        if bad < 0 and small < most:
            # Over what is wider it is laid from every second cell.
            wide = _Grid((ctypes.c_uint32 * 3)(*((n + 1) // 2).tolist()), g.threads, 2 * h)
            x, bad = self._skinned(wide, np.ascontiguousarray(f[::2, ::2, ::2]), np.ascontiguousarray(ball[::2, ::2, ::2]), most)
            i = np.nonzero((ball > small) & (o > -4 * h) & (o < most + 4 * h))
            o[i] = np.minimum(o[i], self._read(wide, lo, x, np.clip(lo + h * np.stack(i[::-1], 1), lo + 3.2 * h, hi_ - 3.2 * h)))
        if bad >= 0:
            i = np.unravel_index(bad, f.shape)
            raise Wrong(f"flesh: what you gave is no number, or too large, at {(lo + h * np.array(i[::-1])).round(4).tolist()}")
        del ball, f
        if self.hide is not None:
            if self.hide > .3 * h:
                np.copyto(o, self._evened(g, o, self.hide, 5 * self.hide), where=np.abs(o) < 3 * self.hide)
        elif fill is not None:
            # As thick as the body is there: evened by three, and between them by the share.
            near = np.nonzero(np.abs(o) < 8 * h)
            at = lo + h * np.stack(near[::-1], 1)
            want = self._usual(at)[2]
            top = min(float(want.max(initial=0)), 15 * h)
            if top > .3 * h:
                levels = [0, *np.geomspace(max(.4 * h, .2 * top), top, 3)] if top > .8 * h else [0, top]
                was = y = o[near]
                # What is evened widely is so from every second cell.
                half = np.ascontiguousarray(o[::2, ::2, ::2])
                wide = _Grid((ctypes.c_uint32 * 3)(*half.shape[::-1]), g.threads, 2 * h)
                for a, b in zip(levels, levels[1:]):
                    x = self._read(wide, lo, self._evened(wide, half, b, 5 * b), np.clip(at, lo + 3.2 * h, hi_ - 3.2 * h)) if b > 3 * h else self._evened(g, o, b, 5 * max(b, h))[near]
                    y = np.where(want > a, was + (x - was) * np.clip((want - a) / (b - a), 0, 1), y)
                    was = x
                o[near] = y
        self._g, self._lo, self._hi, self._f = g, lo, lo + h * (n - 1), np.ascontiguousarray(even(o))
        self.lo, self.hi = lo + 2 * h, self._hi - 2 * h

    def __call__(self, p):
        p = _places("flesh", p)
        if p.ndim < 1 or p.shape[-1] != 3:
            raise Wrong(f"flesh: p is {p.shape}, and places are (n, 3)")
        q = np.ascontiguousarray(p.reshape(-1, 3))
        o = np.full(len(q), np.nan, np.float32)
        if not len(q):
            return o.reshape(p.shape[:-1])
        of, threads = _sums()
        at = _At(q.ctypes.data, len(q), 3, q.dtype == np.float64, threads)
        bad = of.sums_within(ctypes.byref(at), ctypes.byref(self._g), (ctypes.c_double * 3)(*self._lo), _c(self._f), _c(o))
        if bad >= 0:
            raise Wrong(f"flesh: p[{bad}] is {q[bad].tolist()}, and a place is of numbers no larger than 1e9")
        out = np.nonzero(np.isnan(o))[0]
        if len(out):
            o[out] = self._raw(q[out])
        if self.on:
            # At the edge of the grid your own form goes on without a step.
            e = np.minimum(q - self._lo, self._hi - q).min(1) / self.step
            s = np.nonzero((e < 7) & (np.abs(o) < 8 * self.step))[0]
            if len(s):
                t = np.clip((e[s] - 2) / 4.5, 0, 1).astype(np.float32)
                o[s] += (1 - t * t * (3 - 2 * t)) * (self._raw(q[s]) - o[s])
        return o.reshape(p.shape[:-1])

    # ---- how it moves
    def _joints(self):
        """The bones as a tree: its joints, and for each the pieces of lines, radii and all, that move with it."""
        if self._tree:
            return self._tree
        pick = {n: k for k, n in enumerate(self.names)}
        kept = {}
        for soft, of in ((False, self._bones), (True, self._soft)):
            for line, r, up, k in of:
                n = self.names[k]
                side = ("_l" if line[:, 0].mean() > 0 else "_r") if self.mirror and np.abs(line[:, 0]).max() > 1e-9 else ""
                at = self._points[n] * ([-1, 1, 1] if side and (self._points[n][:, 0].mean() > 0) != (line[:, 0].mean() > 0) else [1, 1, 1])
                kept[n + side if side and not n.endswith(("_l", "_r")) else n if not side or (n.endswith("_l") == (line[:, 0].mean() > 0)) else n[:-2] + side] = [line, r, _f64(at), soft]
        del pick
        long = {n: float(np.linalg.norm(np.diff(x[0], axis=0), axis=1).sum()) for n, x in kept.items()}

        def near(p, line):
            """Nearest place on a line: how far, and its share."""
            a, b = (line[:-1], line[1:]) if len(line) > 1 else (line, line)
            e = b - a
            t = np.clip(((p - a) * e).sum(1) / np.maximum((e * e).sum(1), 1e-30), 0, 1)
            d = np.linalg.norm(p - a - t[:, None] * e, axis=1)
            i = int(d.argmin())
            return float(d[i]), float((i + t[i]) / max(len(line) - 1, 1))
        # What is soft and has a bone within it goes along with that.
        along, lines = {}, {n: x for n, x in kept.items() if not x[3]}
        for n, (line, r, _, soft) in kept.items():
            if soft:
                inside = {b: np.mean([near(p, x[0])[0] < 1.3 * max(q) for p, q in zip(line, r)]) for b, x in lines.items() if long[b] > .3 * long[n]}
                best = max(inside, key=inside.get, default=None)
                if best is not None and inside[best] > .55:
                    along[n] = best
                else:
                    lines = {**lines, n: kept[n]}
        bulk = {n: long[n] * float(np.median(x[1].max(1)) + sum(np.median(kept[s][1].max(1)) for s, b in along.items() if b == n)) for n, x in lines.items()}
        if not bulk:
            raise Wrong("flesh: it has no bones to hang a skin on", "flesh({\"spine\": (line, r), ..}, ..), or m.rig(at={..})")
        root = max(bulk, key=bulk.get)
        size = float(np.ptp(np.concatenate([x[0] for x in lines.values()]), axis=0).max())
        # From the thickest on, each time the one that comes nearest to what hangs together already.
        tree, left = {root: (None, 0, False)}, {n for n in lines if n != root and len(lines[n][0]) > 1}
        gaps = {}
        while left:
            for n in left:
                for q in ([n_ for n_ in tree if (n, n_) not in gaps]):
                    ends = [(near(lines[n][0][e], lines[q][0]), e) for e in (0, -1)]
                    (d, at), e = min(ends, key=lambda x: x[0][0])
                    gaps[n, q] = d - .5 * float(np.median(lines[q][1].max(1))), at, e
            n, q = min(((n, q) for n in left for q in tree), key=lambda x: gaps[x][0])
            tree[n] = q, gaps[n, q][1], gaps[n, q][2] == -1
            left.discard(n)
        # Small ends, a heel, an elbow, and what lies within the trunk, a rib, go with the bone they stand on.
        stiff = {n: None for n in lines if len(lines[n][0]) == 1}
        mothers = {q for q, *_ in tree.values()}
        for n, (q, at, turned) in tree.items():
            if q is None or n in mothers:
                continue
            line, r = lines[n][0][::-1] if turned else lines[n][0], lines[n][1]
            thick = float(self._usual_thick(line[-1:])[0])
            if long[n] < 2.4 * float(lines[q][1].max()) or .04 < at < .96 and thick > 3.5 * float(np.median(r)) and long[n] < .5 * size:
                stiff[n] = line[0]
        joints, names, of, first = [], [], [], {}
        floor = np.concatenate([x[0] - [0, 0, 1] * x[1].max(1)[:, None] for x in lines.values()])[:, 2].min()
        names.append("root")
        # At the origin, if it stands there: a game moves the figure by it, and puts what it bumps with round it.
        all_ = np.concatenate([x[0] for x in lines.values()])
        y = 0. if all_[:, 1].min() < 0 < all_[:, 1].max() else lines[root][0][:, 1].mean()
        joints.append((-1, np.array([0., y, 0. if abs(floor) < .08 * np.ptp(all_, axis=0).max() else floor])))
        of.append([])
        for n, (q, at, turned) in tree.items():
            if n in stiff:
                continue
            line, r, pts, soft = lines[n]
            if q is None:       # from its hind or its lower end
                way = line[-1] - line[0]
                turned = way[np.abs(way[1:]).argmax() + 1] * (1, -1)[int(np.abs(way[1:]).argmax())] > 0
            l, r_, pts = (line[::-1], r[::-1], pts[::-1]) if turned else (line, r, pts)
            if n in mothers and q is not None and np.abs(line[:, 0]).max() > 1e-3 * size or len(pts) < 3:
                pts = pts[[0, -1]]
            t = np.array([near(p, l)[1] for p in pts]) * max(len(l) - 1, 1)
            t[0], t[-1] = 0, len(l) - 1
            up = 0 if q is None else self._nearest(first[q], l[0])
            first[n] = []
            for i, (a, b) in enumerate(zip(t, t[1:])):
                if b - a < 1e-6:
                    continue
                s = np.unique(np.r_[a, np.arange(np.ceil(a), np.floor(b) + 1), b])
                cut = lambda x: np.stack([np.interp(s, np.arange(len(l)), x[:, k]) for k in range(x.shape[1])], 1)          # noqa: E731
                piece = cut(l), cut(r_)
                joints.append((up, piece[0][0]))
                names.append(n if len(t) == 2 else f"{n}_{i + 1:02d}")
                of.append([piece])
                up = len(names) - 1
                first[n].append((up, piece[0]))
        every = [x for y in first.values() for x in y]
        for n, at in stiff.items():
            line, r = lines[n][:2]
            at = line[0] if at is None else at
            # By where one begins: a heel is moved by what goes on from it.
            begin = [(np.linalg.norm(joints[i][1] - at), i) for i in range(1, len(names))]
            d, i = min(begin)
            of[i if d < 1.2 * float(r.max()) + 1e-6 else self._nearest(every, at)].append((line, r))
        for n, b in along.items():
            line, r = kept[n][:2]
            i = np.array([self._nearest(first.get(b, every), p) for p in line])
            for k in np.unique(i):
                m = np.nonzero(i == k)[0]
                m = np.arange(max(m[0] - 1, 0), min(m[-1] + 2, len(line)))
                of[k].append((line[m], r[m]))
        self._tree = names, np.array([u for u, _ in joints]), np.array([a for _, a in joints]), of
        return self._tree

    @staticmethod
    def _nearest(of, p):
        def far(line):
            a, b = (line[:-1], line[1:]) if len(line) > 1 else (line, line)
            e = b - a
            t = np.clip(((p - a) * e).sum(1) / np.maximum((e * e).sum(1), 1e-30), 0, 1)
            return np.linalg.norm(p - a - t[:, None] * e, axis=1).min()
        return min(of, key=lambda x: far(x[1]))[0]

    def _usual_thick(self, p):
        """How thick the body is at each place."""
        if self._thick is None:
            return np.full(len(p), float(np.median([np.median(r) for _, r, *_ in self._bones + self._over])), np.float32)
        g, lo, hi, t, *_ = self._thick
        return self._read(g, lo, t, np.clip(np.float32(p), lo + 1.6 * g.cell, hi - 1.6 * g.cell))

    def _shares_of(self, p, skin=True):
        """Of each place how much it goes with each joint: with the bones it lies on, over a joint with both as far as the body is thick there."""
        names, _, at, of = self._joints()
        p, n = np.float32(p), len(p)
        d = np.full((n, len(names)), 9e9, np.float32)
        thick = np.maximum(self._usual_thick(p), .5 * self.step)
        for j, pieces in enumerate(of):
            if pieces:
                d[:, j] = np.maximum(strokes(p, [x for x, _ in pieces], r=[r.mean(1) for _, r in pieces]), 0)
        least = d.min(1, keepdims=True)
        w = np.exp(-np.minimum((d - least) / (.3 * thick[:, None]), 60))
        if skin:
            # A bone on the far side of a gap, a flank behind an elbow, has no part in it.
            i, j = np.nonzero(w > .01)
            a, b = p[i], p[i].copy()
            for k, pieces in enumerate(of):
                m = np.nonzero(j == k)[0]
                if len(m):
                    _, which, along, _ = strokes(a[m], [x for x, _ in pieces], r=[r.mean(1) for _, r in pieces], where=True)
                    first = np.r_[0, np.cumsum([len(x) for x, _ in pieces])[:-1]][which] + along
                    line = np.concatenate([x for x, _ in pieces])
                    b[m] = np.stack([np.interp(first, np.arange(len(line)), line[:, c]) for c in range(3)], 1)
            out = np.zeros(len(i), np.float32)
            for s in (.15, .3, .45, .6):
                out = np.maximum(out, self(a + np.float32(s) * (b - a)))
            w[i, j] *= np.exp(-np.maximum(out - .06 * thick[i], 0) / (.05 * thick[i]))
            none = w.sum(1) < 1e-4
            w[none] = np.exp(-np.minimum((d - least) / (.3 * thick[:, None]), 60))[none]
        return w / w.sum(1, keepdims=True)

    def hung(self, m):
        """The skin you made of it with its own bones, each joint where two of your lines meet, and weights: what m.rig(f) gives."""
        names, up, at, _ = self._joints()
        w = self._shares_of(m.v)
        rounded, e = _rounded(m.f, len(m.v))
        long = np.linalg.norm(m.v[e[:, 0]] - m.v[e[:, 1]], axis=1)
        for _ in range(int(np.clip((.5 * float(np.median(self._usual_thick(m.v))) / max(float(np.median(long)), 1e-9)) ** 2, 2, 60))):
            w = rounded(w)
        best = np.argsort(-w, 1, kind="stable")[:, :4]
        x = np.take_along_axis(w, best, 1)
        x[x < .01] = 0
        if best.shape[1] < 4:
            best, x = (np.pad(y, ((0, 0), (0, 4 - best.shape[1]))) for y in (best, x))
        return m.copy(bones=Bones(names, up, at), joints=best.astype(np.int64), weights=(x / x.sum(1, keepdims=True)).astype(np.float32))

    def _in_pose(self, by, step):
        """All of it with its bones moved so, (joints, 3, 4): each muscle goes along with the bones it lies on, short and thick or long and thin."""
        o = flesh.__new__(flesh)
        o.__dict__.update({k: getattr(self, k) for k in ("fed", "fat", "slack", "hide", "names", "_points")}, step=step, mirror=False, lines={}, _at={}, _thick=None, _tree=None, _bones=[], _over=[], _soft=[])
        if o.hide is not None:
            o.hide = min(o.hide, 7 * step)

        def moved(p, *ways):
            m = np.einsum("nj,jkl->nkl", self._shares_of(p, False), _f64(by))
            return (np.einsum("nkl,nl->nk", m[:, :, :3], p) + m[:, :, 3], *(np.einsum("nkl,nl->nk", m[:, :, :3], w) for w in ways))
        for to, of in ((o._bones, self._bones), (o._soft, self._soft)):
            for line, r, up, k in of:
                line, up = moved(line, up)
                to.append((line, r, up / np.maximum(np.linalg.norm(up, axis=1, keepdims=True), 1e-9), k))
        o.on = o._softly if o._soft else None
        for line, r, up, k in self._over:
            to, up = moved(line, up)
            was, now = (np.linalg.norm(np.diff(x, axis=0), axis=1).sum() for x in (line, to))
            # Lines that the joint has bent sharply are eased, as a muscle is that slides over it.
            to, up = self._sound(to, up / np.maximum(np.linalg.norm(up, axis=1, keepdims=True), 1e-9))
            o._over.append((to, r * float(np.clip((was / max(now, 1e-9)) ** .5, .85, 1.15)), up, k))
        o._drawn()
        return o

    def bent(self, m, turns, step=None):
        """How far each point of m, which m.rig(f) gave bones, goes besides what its weights do when it is bent so, (2, n, 3), half way and all the way: muscles shorten and swell, a knee keeps its
        cap, a fold stays full. turns as posed() takes them: m.shapes["knee"] = f.bent(m, {"shin_l": (60, 0, 0)}), and in a clip that shape goes from 0 to 1 as the knee does."""
        if self.on is not None and not self._soft:
            raise Wrong("flesh: on is a field of yours, and nobody knows how that bends", 'on={"chest": (line, r), ..}')
        names, up, at, _ = self._joints()
        if m.bones is None or list(m.bones.names) != names:
            raise Wrong("flesh: bent() is for a mesh that has the bones of this flesh", "b = m.rig(f), then f.bent(b, ..)")
        for n in turns:
            if n not in names:
                raise Wrong(f"there is no bone {n}; there are {', '.join(names)}")
        v = _f64(m.v)
        want = self(np.float32(v))
        want = np.clip(want, -2 * self.step, 2 * self.step)
        thick = np.maximum(_f64(self._usual_thick(v)), self.step)
        # Felt as far as the bones on either side are long.
        felt = np.zeros(len(v))
        for n in turns:
            j = names.index(n)
            ends = [at[i] for i in range(len(names)) if up[i] == j] + ([at[up[j]]] if up[j] > 0 else [])
            far = max([float(np.linalg.norm(x - at[j])) for x in ends] + [3 * float(self._usual_thick(at[j][None])[0])])
            felt = np.maximum(felt, 1 - _soft((np.linalg.norm(v - at[j], axis=1) / far - .7) / .4))
        on = np.nonzero(felt > 0)[0]
        o, all_ = np.zeros((2, len(v), 3), np.float32), len(v)
        if not len(on):
            return o
        # Only what is felt, and what lies beside it.
        f = m.f[(felt[m.f] > 0).any(1)]
        mine = np.unique(f)
        rank = np.zeros(all_, np.int64)
        rank[mine] = np.arange(len(mine))
        rounded, _ = _rounded(rank[f], len(mine))
        v, want, thick, felt, weights, joints, on = v[mine], want[mine], thick[mine], felt[mine], m.weights[mine], m.joints[mine], rank[on[np.isin(on, mine)]]
        m = Mesh(m.v[mine], rank[f], bones=m.bones, joints=joints, weights=weights)
        put, lap = np.zeros((len(v), 3)), rounded(v) - v
        steps = 2 * int(np.clip(np.ceil(max(np.linalg.norm(x) for x in turns.values()) / 36), 1, 4)) if turns else 2
        for k in range(1, steps + 1):
            # On from where the skin lay a little before: so it never folds over itself, as it does where the weights take it there at once.
            share = k / steps
            t = np.zeros((1, len(names), 3), np.float32)
            for n, x in turns.items():
                t[0, names.index(n)] = np.asarray(x, np.float32) * share
            by = _f64(_stances(m.bones, {"turn": t}, [0])[0])
            whole = k in (steps // 2, steps)
            g = self._in_pose(by, step or (1.5 if whole else 2.2) * self.step)
            turn = np.einsum("nk,nkij->nij", m.weights, by[m.joints][..., :3])
            was = _bent(m, by)
            h, go = g.step, np.einsum("nij,nj->ni", turn, put)
            tetra = np.array([[1, 1, 1], [1, -1, -1], [-1, 1, -1], [-1, -1, 1]]) * .5 * h
            lie = np.einsum("nij,nj->ni", turn, lap)
            for again in range(4):
                for _ in range((24, 12, 6, 3)[again]):
                    x = was + go
                    go += (rounded(x) - x - lie) * 1.2 * np.minimum(2 * felt, 1)[:, None]
                for _ in range(3):
                    p = was[on] + go[on]
                    d = _f64(g(np.float32(np.concatenate([p[None], p + tetra[:, None]]).reshape(-1, 3)))).reshape(5, -1)
                    way = np.tensordot(d[1:].T, tetra, (1, 0)) / (4 * (.5 * h) ** 2)
                    push = np.clip(want[on] - d[0], -h, h) / np.maximum((way * way).sum(1), .25)
                    go[on] += way * push[:, None]
                # Where it has folded all the same, against the way out, it is drawn flat.
                x, out = was + go, np.zeros((len(v), 3))
                out[on] = way
                n = np.cross(x[m.f[:, 1]] - x[m.f[:, 0]], x[m.f[:, 2]] - x[m.f[:, 0]])
                bad = (n * out[m.f].sum(1)).sum(1) < .35 * np.linalg.norm(n, axis=1) * np.linalg.norm(out[m.f].sum(1), axis=1)
                if again % 2 and bad.any():
                    flat = np.zeros((len(v), 1))
                    flat[m.f[bad]] = 1
                    for _ in range(4):
                        flat = np.minimum(1, 2 * rounded(flat))
                    flat *= np.minimum(2 * felt, 1)[:, None]
                    for _ in range(25):
                        x = was + go
                        go += (rounded(x) - x) * flat
            go *= felt[:, None]
            # As it was before the bones turned it.
            put = np.linalg.solve(turn.transpose(0, 2, 1) @ turn + 1e-3 * np.eye(3), np.einsum("nji,nj->ni", turn, go)[..., None])[..., 0]
            long = np.linalg.norm(put, axis=1)
            put *= np.minimum(1, 1.5 * thick / np.maximum(long, 1e-12))[:, None]
            if whole:
                o[k // steps][mine] = put
        return o

    def which(self, p):
        """The name of the muscle or bone nearest to each place, "" where your own form is nearer, and how far along it, 0 to 1."""
        p = _places("flesh", p)
        of = self._bones + self._over
        d, i, at = self._far(p, of, True)
        names = np.array(self.names + [""])[np.array([k for *_, k in of])[i]]
        at = at / np.maximum(np.array([len(l) for l, *_ in of])[i] - 1, 1)
        if self.on:
            names = np.where(_numbers("flesh", "on", self.on(p)) < d - self.step, "", names)
        return names, at


class Row(Mesh):
    """What row() laid: one mesh, its pieces not grown together. each: every piece by itself, as it lies; at (n, 3): where on the line each stands; size (n,): how large each came out;
    which (n,): which of yours; of: by point, which piece. Those of the other side (mirror=True) after all of this one."""


def _room_between(a, b, way, side, up, cells):
    """How far b stands from a along `way`, by the two skins where they face each other, below 0: in it; None where they pass beside each other. a, b: (n, 3) places all over each."""
    x, y = (np.stack([p @ side, p @ up], 1) for p in (a, b))
    lo, hi = np.maximum(x.min(0), y.min(0)), np.minimum(x.max(0), y.max(0))
    if not (hi - lo > 1e-12).all():
        return None
    o = []
    for p, q, s in ((a, x, 1), (b, y, -1)):
        on = ((q >= lo) & (q <= hi)).all(1)
        k = np.minimum(((q[on] - lo) / (hi - lo) * cells).astype(int), cells - 1) @ [cells, 1]
        g = np.full(cells * cells, -np.inf)
        np.maximum.at(g, k, s * (p[on] @ way))
        o.append(s * g)
    gap = o[1] - o[0]
    gap = gap[np.isfinite(gap)]
    return float(gap.min()) if len(gap) else None


def row(line, pieces, size=1, many=None, gap=0, up=(0, 0, 1), out=None, lean=0, turn=0, which=None, between=None, shut=None, mirror=False):
    """Pieces of your own set one against the next along a line: teeth in a jaw, plates on a back, knuckles, beads. A mesh again, with each, at, size, which, of.
    line: (k, 3), where their necks stand, in the order they follow. pieces: one Mesh, or several, each drawn round 0: x on along the line, -y out to lip or cheek, z up out of the line, its root below 0.
    which: which of them stands where, a number for each, or a function of the share of the way, 0..1; else evenly, the first at the first end.
    size: how large, 1 as drawn: one number, or one for each of several places evenly along the line. many: so many, all made larger or smaller alike till they fill the line; without it as many as do so nearest to size.
    gap: metres from one to the next where they come nearest; 0: they touch; below 0: one is pushed into the next. turn: degrees each is turned about its own z: they lie over one another as shingles do. lean: degrees outward. As size.
    up: where z goes, out: where -y goes, (3,) or one a point of the line; out without a word: away from the inside of its bend.
    between=(the row above, already laid), shut=f(p): the places p of this row with the jaw shut, e.g. lambda p: turned about the hinge: each then stands where two of the other meet, as large as its
    room, and so far inward that it passes behind them."""
    x = _numbers("row", "line", line)
    if x.ndim != 2 or x.shape[1] != 3 or len(x) < 2 or not (np.abs(x) <= 1e6).all():
        raise Wrong(f"row: line is {x.shape}, and it is (k, 3), two points or more, metres")
    pieces = [pieces] if isinstance(pieces, Mesh) else list(pieces) if isinstance(pieces, (list, tuple)) else []
    if not pieces or not all(isinstance(m, Mesh) and len(m.f) for m in pieces):
        raise Wrong("row: pieces is a Mesh, or a list of them", "one tooth of yours, ra.surface(tooth, ..)")
    long = float(np.linalg.norm(np.diff(x, axis=0), axis=1).sum())
    if not long > 1e-9:
        raise Wrong("row: all points of the line lie in one place")
    if between is None and shut is not None:
        raise Wrong("row: shut says how this row lies against another, and there is none", "between=upper")
    if between is not None and (not isinstance(between, Row) or len(between.each) < 2):
        raise Wrong("row: between is a row already laid, of two pieces or more", "upper = ra.row(..); lower = ra.row(line, tooth, between=upper, shut=f)")
    if many is not None and between is not None:
        raise Wrong("row: between= says how many, and so does many", "one of the two")
    if many is not None and not (isinstance(many, (int, np.integer)) and 1 <= many <= 2000):
        raise Wrong(f"row: many is {many!r}, and it is a whole number, 1 to 2000")
    n = 513
    one = lambda y: y / np.maximum(np.linalg.norm(y, axis=-1, keepdims=True), 1e-30)          # noqa: E731
    q = _smooth(np.c_[x, np.arange(len(x))], long / 1500, 3)
    go = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q[:, :3], axis=0), axis=1))]
    long = float(go[-1])
    share = np.interp(np.linspace(0, long, n), go, q[:, 3]) / (len(x) - 1)
    q = np.stack([np.interp(np.linspace(0, long, n), go, q[:, k]) for k in range(3)], 1)
    step = long / (n - 1)
    along = one(_evened(np.gradient(q, axis=0), np.full(n, .03 * long), np.arange(n)[:, None] * [step, 0, 0]))

    def ways(name, y):
        y = _numbers("row", name, y)
        if y.shape not in ((3,), (len(x), 3)) or not (np.linalg.norm(y, axis=-1) > 1e-9).all() or not np.isfinite(y).all():
            raise Wrong(f"row: {name} is {y.shape}, and it is a way, (3,), or one for each of the {len(x)} points of the line")
        return np.broadcast_to(y, (n, 3)) if y.ndim == 1 else np.stack([np.interp(share, np.linspace(0, 1, len(x)), y[:, k]) for k in range(3)], 1)

    def places(name, y, least):
        y = np.atleast_1d(_numbers("row", name, y))
        if y.ndim != 1 or not len(y) or not ((y >= least) & (np.abs(y) <= 1e6)).all():
            raise Wrong(f"row: {name} is {y.shape}, and it is one number{', over 0' if least > 0 else ''}, or a list of them, evenly along the line")
        return np.interp(np.linspace(0, 1, n), np.linspace(0, 1, len(y)), y)
    top = ways("up", up)
    top = top - (top * along).sum(1, keepdims=True) * along
    if not (np.linalg.norm(top, axis=1) > 1e-3).all():
        raise Wrong("row: up runs along the line", "the way the pieces stand out of it")
    top = one(top)
    side = np.cross(top, along)
    if out is None:
        bow = q.mean(0) - (q[0] + q[-1]) / 2
        way = bow if np.linalg.norm(bow) > .02 * long else q.mean(0) * [1, 0, 0] if abs(q.mean(0)[0]) > .02 * long else np.array([0, -1., 0])
        side = side * (np.sign((side @ way).sum()) or 1.)
    else:
        sign = np.sign((side * ways("out", out)).sum(1))
        side = side * (np.sign(sign.sum()) or 1.)
    size, lean, turn, gap = places("size", size, 1e-9), places("lean", lean, -360), places("turn", turn, -360), places("gap", gap, -1e6)
    flip = bool((np.cross(along, -side) * top).sum() < 0)
    # Where it is asked how near two come: their points, and on large triangles some more.
    spread = []
    for m in pieces:
        a = _f64(m.v)[np.asarray(m.f)]
        m_ = [_f64(m.v), a.mean(1)] + [(a[:, k] + a[:, k - 1]) / 2 for k in range(3)]
        spread.append(np.concatenate(m_))
    tall = [max(float(p[:, 2].max()), 1e-9) for p in spread]

    def chosen(s, i, of):
        if which is None:
            return min(int(s / long * len(pieces)), len(pieces) - 1)
        k = which(float(np.clip(s / long, 0, 1))) if callable(which) else list(which)[min(i, len(which) - 1)]
        if not isinstance(k, (int, np.integer)) or not 0 <= k < len(pieces):
            raise Wrong(f"row: which gives {k!r}, and it is 0 to {len(pieces) - 1}, one of the pieces")
        return int(k)
    at = lambda y, s: np.array([np.interp(s / step, np.arange(n), y[:, k]) for k in range(3)]) if y.ndim == 2 else float(np.interp(s / step, np.arange(n), y))        # noqa: E731

    def laid(p, s, k, push=0.):
        """Places of a piece with its foot at s along the line, k times as large."""
        a, z = one(at(along, s)), at(top, s)
        z = one(z - z @ a * a)
        y = -one(at(side, s) - at(side, s) @ a * a - at(side, s) @ z * z)
        t, u = np.radians(at(turn, s)), np.radians(at(lean, s))
        p = p * k
        p = np.stack([p[:, 0] * np.cos(t) - p[:, 1] * np.sin(t), p[:, 0] * np.sin(t) + p[:, 1] * np.cos(t), p[:, 2]], 1)
        p = np.stack([p[:, 0], p[:, 1] * np.cos(u) - p[:, 2] * np.sin(u), p[:, 1] * np.sin(u) + p[:, 2] * np.cos(u)], 1)
        beyond = s - np.clip(s, 0, long)
        return at(q, s) + a * beyond + p[:, :1] * a + (p[:, 1:2] - push) * y + p[:, 2:] * z

    def off(a, b, s, k):
        """From one to the next, where they stand over the line."""
        w, z = one(at(along, s)), at(top, s)
        z = one(z - z @ w * w)
        return _room_between(a, b, w, np.cross(z, w), z, int(np.clip((min(len(a), len(b)) / 6) ** .5, 6, 40)))

    def chain(big, count):
        """Each against the one before it, from the line's first end on: [(s, piece, size)], and where the last one ends."""
        o, s, end, was = [], 0., 0., None
        while len(o) < count:
            i, k = len(o), None
            if was is None:
                for _ in range(4):
                    k, kind = big * at(size, s), chosen(s, i, count)
                    s = max(-float(spread[kind][:, 0].min()) * k, 0)
            else:
                s0 = s
                k, kind = big * at(size, s), chosen(s, i, count)
                wide = float(np.ptp(spread[kind][:, 0])) * k
                s = s0 + .5 * (wide + float(np.ptp(spread[o[-1][1]][:, 0])) * o[-1][2])
                for _ in range(14):
                    k, kind = big * at(size, s), chosen(s, i, count)
                    d = off(was, laid(spread[kind], s, k), (s + s0) / 2, k)
                    d = (.25 * wide if d is None else d) - at(gap, s)
                    s = max(s - np.clip(d, -.6 * wide, .6 * wide), s0 + .02 * wide)
                    if abs(d) < 2e-3 * wide:
                        break
            was = laid(spread[kind], s, k)
            o.append((s, kind, k))
            end = s + float(spread[kind][:, 0].max()) * k
            if count > 2000 and end > long * 1.5 or len(o) > 2000:
                break
            if count == 1 << 30 and end >= long:
                break
        return o, end
    wrong = []
    if between is None:
        if many is None:
            o, end = chain(1., 1 << 30)
            if len(o) > 2000:
                raise Wrong("row: over 2000 pieces for this line", "larger ones: size=")
            before = o[-2][0] + float(spread[o[-2][1]][:, 0].max()) * o[-2][2] if len(o) > 1 else 0
            many = len(o) - (len(o) > 1 and long - before < end - long)
        lo, hi, big = None, None, 1.
        for _ in range(12):
            o, end = chain(big, int(many))
            if abs(end - long) < 1e-3 * long:
                break
            lo, hi = (big, hi) if end < long else (lo, big)
            big = big * np.clip(long / end, .2, 5)
            if lo and hi and not lo < big < hi:
                big = (lo + hi) / 2
        o = [(s, kind, k, 0.) for s, kind, k in o]
    else:
        n_ = len(between.each) // (2 if between.both else 1)
        meets = (between.at[:n_ - 1] + between.at[1:n_]) / 2
        if shut is None:
            shut = lambda p: p          # noqa: E731
        def closed(p):
            y = _numbers("row", "shut", shut(p))
            if y.shape != p.shape:
                raise Wrong(f"row: shut gave {y.shape} for {p.shape} places, and it gives each place where it is then")
            return y
        mine = closed(q)
        o = []
        for m in meets:
            i = int(np.linalg.norm(mine - m, axis=1).argmin())
            if 0 < i < n - 1:
                o.append(i * step)
        o = sorted(set(o))
        if len(o) < 2:
            raise Wrong("row: with the jaw shut this line does not run along the row above", "shut=: a function that gives the places of this row where they are then")
        # As large as the room from one to the next: the ends of each halfway, then till they touch.
        k = []
        for i, s in enumerate(o):
            kind = chosen(s, i, len(o))
            room = min([abs(s - y) for y in (o[max(i - 1, 0)], o[min(i + 1, len(o) - 1)]) if y != s])
            k.append([s, kind, room / float(np.ptp(spread[kind][:, 0]))])
        for _ in range(8):
            p = [laid(spread[b], a, c) for a, b, c in k]
            d = [off(p[i], p[i + 1], (k[i][0] + k[i + 1][0]) / 2, 1) for i in range(len(k) - 1)]
            d = [0 if y is None else y - at(gap, k[i][0]) for i, y in enumerate(d)]
            for i, y in enumerate(k):
                room = min([d[j] for j in (i - 1, i) if 0 <= j < len(d)])
                y[2] *= float(np.clip(1 + .9 * room / (float(np.ptp(spread[y[1]][:, 0])) * y[2]), .5, 1.5))
        # What is left open between two closes from the middle one outward.
        mid = len(k) // 2
        for side_, run in ((1, range(mid + 1, len(k))), (-1, range(mid - 1, -1, -1))):
            for i in run:
                for _ in range(6):
                    a, b = k[i - side_], k[i]
                    two = [laid(spread[y[1]], y[0], y[2]) for y in ((a, b) if side_ > 0 else (b, a))]
                    d = off(*two, (a[0] + b[0]) / 2, 1)
                    if d is None:
                        break
                    b[0] -= side_ * (d - at(gap, b[0]))
        # Behind those above it with the jaw shut: inward as far as it takes, its neighbours coming along.
        above = np.concatenate([_f64(m.v)[np.asarray(m.f)].mean(1) for m in between.each[:n_]] + [_f64(m.v) for m in between.each[:n_]])
        push = np.zeros(len(k))
        for i, (s, kind, big) in enumerate(k):
            p = closed(laid(spread[kind], s, big))
            j = int(np.clip(round(s / step), 1, n - 2))
            a, z = one(mine[j + 1] - mine[j - 1]), at(top, s)
            w = closed(np.stack([at(q, s), at(q, s) + 1e-3 * at(side, s), at(q, s) + 1e-3 * z]))
            y = one(w[1] - w[0])
            near = above[np.linalg.norm(above - p.mean(0), axis=1) < 2 * float(np.ptp(p, axis=0).max())]
            d = _room_between(p, near, y, a, np.cross(y, a), 14) if len(near) else None
            push[i] = 0 if d is None else max(-d, 0)
        push = np.array([max(push[max(i - 1, 0):i + 2].max() * .8, push[i]) for i in range(len(push))])
        if push.max() > 1.2 * max(np.ptp(spread[b][:, 1]) * c for _, b, c in k):
            wrong.append(f"row: to pass behind those above, it was set {push.max() * 1e3:.2g} mm inward of its line. Fix: the line itself further in, or shut=")
        o = [(*y, e) for y, e in zip(k, push)]
    each = []
    for s, kind, k, e in o:
        m = pieces[kind].copy()
        m.v = np.float32(laid(_f64(m.v), s, k, -e))
        if m.n is not None:
            m.n = None
        if flip:
            m.f = np.asarray(m.f)[:, ::-1]
            if m.uv is not None:
                m.uv = m.uv[:, ::-1]
        each.append(m)
    stand = np.array([at(q, s) for s, *_ in o])
    both = bool(mirror)
    if both:
        for m in list(each):
            m = m.copy()
            m.v = m.v * np.float32([-1, 1, 1])
            m.f = np.asarray(m.f)[:, ::-1]
            if m.uv is not None:
                m.uv = m.uv[:, ::-1]
            each.append(m)
        stand = np.concatenate([stand, stand * [-1, 1, 1]])
    names = list(dict.fromkeys(y for m in each for y in m.mats))
    first = np.r_[0, np.cumsum([len(m.v) for m in each])]
    r = Row(np.concatenate([m.v for m in each]), np.concatenate([np.asarray(m.f, np.int64) + y for m, y in zip(each, first)]), mat=np.concatenate([np.array([names.index(y) for y in m.mats])[m.mat] for m in each]), mats=names,
            uv=np.concatenate([m.uv for m in each]) if all(m.uv is not None for m in each) else None, c=np.concatenate([m._shades() for m in each]) if all(m.c is not None for m in each) else None)
    for m in pieces:
        r.looks = {**m.looks, **r.looks}
    times = 1 + both
    r.each, r.at, r.both = each, stand, both
    r.which, r.size = np.tile([y[1] for y in o], times), np.tile([y[2] for y in o], times)
    r.of = np.repeat(np.arange(len(each)), np.diff(first))
    if wrong:
        r.told = _shown({"wrong": wrong})
    return r


class _Risen:
    """risen(): a skin that rises to what grows out of it."""
    def __init__(self, f, g, at, high, much):
        self.f, self.g, self.at, self.high, self.much = f, g, at, high, much
        wide = np.diff(at)
        way = np.diff(high) / wide
        both = way[1:] * way[:-1]
        self.way = np.r_[0. if at[0] > 0 else way[0], np.where(both > 0, 2 * both / np.where(both > 0, way[1:] + way[:-1], 1), 0), 0]

    def __call__(self, p):
        p = _places("risen", p)
        d, g = (np.array(_numbers("risen", n, f(p), np.float32)) for n, f in (("f", self.f), ("g", self.g)))
        if d.shape != p.shape[:-1] or g.shape != d.shape:
            raise Wrong(f"risen: f gave {d.shape} and g {g.shape} for {p.shape} places, and each is to be one number a place")
        top = float(np.abs(self.high).max())
        on = np.nonzero((g < self.at[-1]) & (np.abs(d) < 4 * top + self.at[-1]))
        if len(on[0]):
            x = np.clip(g[on], self.at[0], self.at[-1])
            i = np.clip(np.searchsorted(self.at, x, "right") - 1, 0, len(self.at) - 2)
            w = self.at[i + 1] - self.at[i]
            u = (x - self.at[i]) / w
            h = (1 + 2 * u) * (1 - u) ** 2 * self.high[i] + u * (1 - u) ** 2 * w * self.way[i] + u * u * (3 - 2 * u) * self.high[i + 1] - u * u * (1 - u) * w * self.way[i + 1]
            if self.much is not None:
                k = _numbers("risen", "much", self.much(p[on]))
                if k.shape not in ((), h.shape):
                    raise Wrong(f"risen: much gave {k.shape} for {h.shape} places, and it is to be one number each")
                h = h * k
            d[on] -= np.float32(h)
        return d


def risen(f, g, at, high, much=None):
    """The skin f where something grows out of it, a field again: bone swells to a horn's foot, skin climbs a spike, a gum a tooth. g: that thing as a field of yours, metres, below 0 in it
    (ra.strokes(p, [horn], r=..)); at, high: at so many metres from it the skin stands so much higher, at going up, the last high 0, smooth between: at=[0, .003, .012, .05], high=[.002, .006, .008, 0]: a
    fold that turns in to the horn, a boss of bone, and down to the brow. much: times so high, a function of places: lumps by noise, more in front. The thing itself is a mesh of its own, its root deep in."""
    for name, x in (("f", f), ("g", g)) + ((("much", much),) if much is not None else ()):
        if not callable(x):
            raise Wrong(f"risen: {name} is a function of places, as surface() takes it", "lambda p: ra.strokes(p, [horn], r=radii)")
    at, high = (np.atleast_1d(_numbers("risen", n, x)) for n, x in (("at", at), ("high", high)))
    if at.ndim != 1 or at.shape != high.shape or len(at) < 2 or not (np.diff(at) > 1e-9).all() or not 0 < at[-1] <= 1e6 or not (np.abs(high) <= 1e6).all() or not np.isfinite(at).all():
        raise Wrong(f"risen: at is {at.shape} and high {high.shape}: as many of each, two or more, metres, at going up")
    if abs(high[-1]) > 1e-3 * np.abs(high).max():
        raise Wrong(f"risen: the last of high is {high[-1]:g}, and there the skin would stand as a step", "a last place further out, 0 high")
    return _Risen(f, g, at, high, much)


def lids(f, upper, lower, ball, **more):
    """Lids round an eye in a skin of yours: opening(f, upper, lower, ball=((x, y, z), r), ..), by the name one looks for. f: your whole head as a function of places, whatever lies within it; what comes back is one too."""
    return opening(f, upper, lower, ball=ball, **more)


def lips(f, upper, lower, into=None, **more):
    """Lips round a mouth in a skin of yours: opening(f, upper, lower, into=throat, over=, under=, part=, ..), by the name one looks for. f: your whole head as a function of places; what comes back is one too."""
    return opening(f, upper, lower, into=into, **more)


class opening:
    """An opening in a living skin, a field as f is, for surface(), carve(), melt() and further openings: lids, lips, a nostril, an ear's hole, a gill, a wound, a maw.
    o = ra.opening(f, upper, lower, ..). upper, lower: its two edges, points (k, 3) near the skin or (k, 2), x and z as seen from the front, smooth between them, from one corner to the other; they meet there. An upright slit, a gill: either side is the upper.
    thick: how far its walls go in, the thickness of lid or lip; behind them lies into=, a field of yours that is below 0 in the hollow (throat, passage), or nothing: a pocket. The hollow comes no
    nearer to the skin than that but through the opening. ball=((x, y, z), r): it lies round an eyeball: the skin near it is drawn on the ball as far as reach, thick over it, and the ball's room is hollow.
    roll: how round the edge is, metres. over=, under=: how the skin beyond the upper and the lower edge rises, [(metres from the edge, metres high), ..], the first at 0: a full lip, a fold, a bag.
    part: 1 as drawn, 0 closed, a crease between two rolled edges, over 1 wider; meet: where they close, 0 at the lower line, 1 at the upper. soft: the share of its length in which it runs out at a corner.
    thick, roll, part, and each number of over and under: one number, or one a point of the upper line; a pair for the edges: (upper, lower). soft: also (first corner, last). mirror=True: and at -x.
    corner=.03: the cheek's skin stretched from lip to lip at each corner, its free edge so many metres in from it at the lips, a hollow bow between; (metres, thick, folds high), or a pair of these,
    (first corner, last), None: none there. Without it an open mouth ends as a slit does. It folds away when to() shuts it.
    o.along("upper", 30, deep=, at=): places on the finished edge for lashes, teeth, a wet line. o.near(p): how far p is from the edge, for colours."""
    _N = 129

    def __init__(self, f, upper, lower, thick=None, into=None, ball=None, reach=None, roll=None, over=(), under=(), part=1, meet=None, soft=None, mirror=False, corner=None):
        if not callable(f):
            raise Wrong("opening: f is a function of places, as surface() takes it", "lambda p: .., or what through(), melt() and carve() give")
        if into is not None and not callable(into):
            raise Wrong("opening: into is a field of yours, below 0 in the hollow", "lambda p: ra.strokes(p, [way in], r=.004)")
        n, given = self._N, []
        for name, x in (("upper", upper), ("lower", lower)):
            x = _numbers("opening", name, x)
            if x.ndim != 2 or x.shape[1] not in (2, 3) or len(x) < 2 or not (np.abs(x) <= 1e6).all():
                raise Wrong(f"opening: {name} is {x.shape}, and it is (k, 3), or (k, 2) as seen from the front, two points or more, metres")
            given.append(x if x.shape[1] == 3 else np.insert(x, 1, np.nan, 1))
        a, b = given
        off = lambda p, q: float(np.nansum((p - q) ** 2) ** .5)                 # noqa: E731
        turned = off(a[0], b[0]) + off(a[-1], b[-1]) > off(a[0], b[-1]) + off(a[-1], b[0])
        self._many = len(a), len(b)
        self._turned = turned
        lines, self._share = [], []
        for x in (a, b[::-1] if turned else b):
            flat = np.isnan(x[:, 1])
            q = _smooth(np.c_[np.where(np.isnan(x), 0, x), np.arange(len(x))], float(np.linalg.norm(np.diff(np.nan_to_num(x), axis=0), axis=1).sum()) / 600, 3)
            go = np.r_[0, np.cumsum(np.linalg.norm(np.diff(q[:, :3], axis=0), axis=1))]
            q = np.stack([np.interp(np.linspace(0, go[-1], n), go, q[:, k]) for k in range(4)], 1)
            self._share.append(q[:, 3])
            if flat.any():
                q[:, 1] = np.nan
            lines.append(q[:, :3])
        self.long = long = float(max(np.linalg.norm(np.diff(np.nan_to_num(x), axis=0), axis=1).sum() for x in lines))
        if not long > 1e-9:
            raise Wrong("opening: all points of the lines lie in one place")
        wrong = []
        gap = [off(lines[0][k], lines[1][k]) for k in (0, -1)]
        if max(gap) > .06 * long:
            wrong.append(f"opening: the two edges end {max(gap) * 1e3:.2g} mm apart at {np.nan_to_num(lines[0][-int(gap[1] > gap[0])]).round(4).tolist()}, and were led together. Fix: the same corner in both")
        for k, near in ((0, np.linspace(1, 0, n)), (-1, np.linspace(0, 1, n))):
            to = (lines[1][k] - lines[0][k]) / 2 * np.clip(near * 5 - 4, 0, 1)[:, None]
            lines[0], lines[1] = lines[0] + to, lines[1] - to
        # ---- the numbers, by place along each edge
        if ball is not None:
            try:
                self.ball = _f64(ball[0]), float(ball[1])
            except (TypeError, ValueError, IndexError):
                self.ball = None
            if self.ball is None or self.ball[0].shape != (3,) or not np.isfinite(self.ball[0]).all() or not self.ball[1] > 0:
                raise Wrong("opening: ball is ((x, y, z) its middle, its radius)")
        else:
            self.ball = None
        r = self.ball[1] if self.ball else 0
        thick = (.14 * r if r else .12 * long) if thick is None else thick
        self.thick = self._along2("thick", thick, 1e-9)
        self.roll = self._along2("roll", .4 * self.thick if roll is None else roll, 0)
        self.reach = .6 * r if reach is None else float(reach)
        meet = (.2 if r else .5) if meet is None else float(meet)
        part = self._along2("part", part, 0)[:1]
        # ---- where they lie: on the skin, or on the ball
        x = np.concatenate(lines)
        far = 10 * long + float(np.nanmax(np.abs(x)))
        c = carve(f, (-far,) * 3, (far,) * 3)
        try:
            drawn, x = x, c._on_skin(x.copy(), np.full(len(x), .04 * long), np.full(len(x), 2. * long))[0]
        except Wrong as e:
            raise Wrong(str(e).split(" Fix:")[0].replace("carve: a line", "opening: an edge"), "draw it nearer to the form") from None
        across = max(float(np.linalg.norm((x[0] - x[n - 1] + x[n] - x[-1]) / 2)), .2 * long)
        way = np.asarray(c._on_skin(x[:n] / 2 + x[n:] / 2, np.full(n, .3 * across), np.full(n, 9. * long))[1])
        self.front = _unit(way.mean(0))
        if r:
            # As it was drawn, seen from where the eye looks: only how deep it lies is the ball's to say, and beyond the ball the skin's.
            drawn = np.where(np.isnan(drawn), x, drawn)
            q = drawn - self.ball[0]
            side = np.linalg.norm(q - (q @ self.front)[:, None] * self.front, axis=1) / (r + self.thick.reshape(-1))
            w = np.clip((1.05 - side) / .35, 0, 1)
            w = w * w * (3 - 2 * w)
            deep = w * (r + self.thick.reshape(-1)) * np.sqrt(np.maximum(1 - side ** 2, 0)) + (1 - w) * ((x - self.ball[0]) @ self.front)
            skin, x = x, drawn + (deep - q @ self.front)[:, None] * self.front
        gap = np.abs((x - skin) @ self.front).reshape(2, n) if r else np.zeros((2, n))
        a, b = x[:n], x[n:]
        self.middle = m = (a + b) / 2
        # A sheet bent along the opening, straight across it, goes through it; walls go in square to that, and all is drawn on it. Round a snout the mouth itself says how it lies.
        go = m[-1] - m[0]
        bow = m[n // 2] - (m[0] + m[-1]) / 2
        deep = float(np.clip(2 * np.linalg.norm(bow) / max(np.linalg.norm(go), 1e-12) - 1, 0, 1)) * 2
        self.front = _unit(self.front + deep * _unit(bow))
        self.front = _unit(self.front - deep / 2 * (self.front @ go) * go / max(go @ go, 1e-30))
        go = go - self.front * (go @ self.front)
        self.go = go = _unit(go) if np.linalg.norm(go) > .02 * long else _unit(np.cross(self.front, (a - b).sum(0)))
        self.up = np.cross(go, self.front)
        self.up *= np.sign(((a - b) @ self.up).sum()) or 1.
        plan = m @ np.stack([go, self.front], 1)
        if deep:
            # Hollow nowhere: before a hollow two places of it would be equally near.
            across, plan = plan, []
            for q in across:
                while len(plan) > 1 and (plan[-1][0] - plan[-2][0]) * (q[1] - plan[-1][1]) >= (plan[-1][1] - plan[-2][1]) * (q[0] - plan[-1][0]):
                    plan.pop()
                plan.append(q)
            plan = np.array(plan)
        else:
            x = np.linspace(plan[:, 0].min(), plan[:, 0].max(), 4 * n)
            u = 2 * (plan[:, 0] - x[0]) / (x[-1] - x[0]) - 1
            k = np.clip(np.polyfit(u, plan[:, 1], 2)[0], -(x[-1] - x[0]) ** 2 / ((6.4 if r else 9) * long), 0)
            plan = np.stack([x, (plan[:, 1] - k * u * u).mean() + k * np.linspace(-1, 1, 4 * n) ** 2], 1)
        go = np.r_[0, np.cumsum(np.linalg.norm(np.diff(plan, axis=0), axis=1))]
        plan = np.stack([np.interp(np.linspace(0, go[-1], n), go, plan[:, k]) for k in (0, 1)], 1)
        for _ in range(3 * (deep > 0)):
            plan = _evened(plan, np.full(n, .08 * long), plan)
        self.step = np.r_[0, np.cumsum(np.linalg.norm(np.diff(plan, axis=0), axis=1))]
        way = np.gradient(plan, axis=0)
        self.plan, self.way = plan, way / np.maximum(np.linalg.norm(way, axis=1, keepdims=True), 1e-30)
        self.first = np.float32(m)
        self._first3 = np.float32(np.concatenate([a, b]))
        # ---- the same on that sheet: along, up, and how far before it
        a, b = self._flat(a), self._flat(b)
        # What stands further before the edges than the skin does there, a snout, a horn, is as far from them as that.
        self.slack = np.float32(gap + 1.5 * self.thick + .15 * np.abs(a - b)[:, 1])
        self.bulge = np.float32(self.slack.max(0) + .6 * np.abs(a - b)[:, 1])         # the skin between the edges may stand so far before them; what is still further out is not cut through
        at = float((b - a)[:, 1].max())
        if at > .03 * long:
            i = int((b - a)[:, 1].argmax())
            wrong.append(f"opening: the lower edge lies {at * 1e3:.2g} mm above the upper one at {x[n + i].round(4).tolist()}. Fix: upper is the one above, all along")
        # A corner of a round hole is none: it does not run out there.
        blunt = []
        for k, s in ((0, 1), (-1, -1)):
            j = s * max(n // 16, 1) + k
            blunt.append(float(_unit(a[j] - a[k]) @ _unit(b[j] - b[k])) < -.6)
        self.whole = a, b, meet
        z = b + meet * (a - b)
        a, b = z + (a - z) * part[0][:, None], z + (b - z) * part[0][:, None]
        self.edge, self.depth = np.float32(np.concatenate([a, b])[:, :2]), np.stack([a[:, 2], b[:, 2]])
        a, b = a[:, :2], b[:, :2]
        self.shut = float(np.abs(a - b).max()) < 1e-6 * long
        self.mid = (a + b) / 2
        self.even = not any(blunt)
        self.mid[:, 0] = np.maximum.accumulate(self.mid[:, 0])
        soft = np.broadcast_to(.18 if soft is None else _f64(soft), 2) * (~np.array(blunt) if soft is None else 1)
        if not ((soft >= 0) & (soft <= 1)).all():
            raise Wrong("opening: soft is 0 to 1, a share of its length, or two of them")
        t = np.linspace(0, 1, n)
        e = np.ones(n)
        for s, y in zip(soft, (t, 1 - t)):
            if s > 0:
                y = np.clip(y / s, 0, 1)
                e *= y * y * (3 - 2 * y)
        self.roll = np.minimum(self.roll, .9 * self.thick) * e
        self.fine = []
        self.rise = [self._profile(name, q, e) for name, q in (("over", over), ("under", under))]
        self.f, self.into, self.mirror = f, into, bool(mirror)
        self.webs = self._corners(corner, a, b)
        self.far = float(np.ptp(self.edge[:, 1]) + max(self.reach, *(h[1] for h in self.rise if h), 2.5 * float(self.roll.max()), 0) + 1.2 * self.thick.max())
        self.deep = max(1.1 * float(self.thick.max()), .6 * r) + (1 if into is None else 2) * float(np.abs(a - b)[:, 1].max()) / 2 + 2 * float(self.roll.max())
        if into is not None:
            self.far += float(np.ptp(self.edge[:, 1]))        # the funnel
        if into is not None and not self.shut:
            q = m[n // 8:-n // 8, None] - self.front * (float(self.thick.mean()) + np.linspace(0, np.abs(a - b)[:, 1].max(), 6))[:, None]
            q = q.reshape(-1, 3)
            d = _numbers("opening", "into", into(q))
            if d.shape != (len(q),):
                raise Wrong(f"opening: into gave {d.shape} for {q.shape} places, and it is to be one number each")
            if d.min() > .1 * long:
                wrong.append(f"opening: it ends on a floor: the hollow behind it is {d.min() * 1e3:.2g} mm off at the nearest, {q[int(d.argmin())].round(4).tolist()}. Fix: into= from there on, or thicker")
        if not wrong and not self.shut:
            # Half as deep as its walls go, all along its middle, it is to be open.
            q = np.float32(m[n // 4:-n // 4, None] - self.front * (self.thick.mean(0)[n // 4:-n // 4, None] * [.3, .5, .8])[..., None])
            d = self._cut(q.reshape(-1, 3), np.float32(f(q.reshape(-1, 3)))).reshape(q.shape[:2])
            if d.max() <= 0:
                wrong.append(f"opening: it does not open: {.5e3 * float(self.thick.mean()):.2g} mm under the skin all of it is solid, by {-1e3 * float(d.max()):.2g} mm at the least, and its edges lie {1e3 * float(np.abs(a - b)[:, 1].max()):.2g} mm apart at the most. Fix: edges further apart, or part=1")
        self.told = _shown({"wrong": wrong}) if wrong else {}

    def _corners(self, corner, a, b):
        """The skins at the corners: [(0 first or 1 last, metres in, thick, folds high)]."""
        if corner is None:
            return []
        two = corner if isinstance(corner, (list, tuple)) and len(corner) == 2 and any(x is None or np.ndim(x) for x in corner) else [corner, corner]
        o = []
        for k, x in enumerate(two):
            if x is None:
                continue
            x = np.atleast_1d(_numbers("opening", "corner", x))
            if x.shape not in ((1,), (2,), (3,)) or not (x >= 0).all() or not 0 < x[0] < .5 * self.long:
                raise Wrong(f"opening: corner is {np.round(x, 5).tolist()}: metres in from the corner, under half of its length of {self.long:.3g}, how thick, how high its folds are; or a pair, (first corner, last)")
            i = np.arange(self._N)[:: -1 if k else 1]
            tall = float(np.interp(x[0], np.abs(self.mid[i, 0] - self.mid[i[0], 0]), np.abs(a - b)[i, 1]))
            thick = float(x[1]) if len(x) > 1 and x[1] > 0 else .35 * float(self.thick.mean())
            o.append((k, float(x[0]), thick, float(x[2]) if len(x) > 2 else .25 * thick, max(tall, 1e-9)))
        return o

    def _web(self, q, s, t, v, before, thick):
        """How far places are from the skins at the corners, below 0 in them."""
        o = np.full(len(q), 1e6, np.float32)
        if self.shut:
            return o
        x = np.interp(t, np.arange(self._N), self.mid[:, 0])
        for k, far, thin, folds, tall in self.webs:
            a = x - self.mid[0, 0] if not k else self.mid[-1, 0] - x
            u = a / far
            # Its free edge: furthest in at the lips, a bow between them; there it is a little thicker, a cord. Further from the corner it lies deeper, and its middle deeper than where it leaves the lips.
            bow = 4 * v * (1 - v)
            edge = far * (1 - .42 * bow)
            deep = .8 * thin + folds + thick * (.3 * np.clip(u, 0, 1.5) + .45 * bow * np.clip(u * 1.5, 0, 1))
            # A skin thinner than two cells comes out in rags: nobody sees in there how thick it is, and everybody that it is torn.
            thin = max(thin, 2. * (_cell or 0.))
            wave = folds * np.cos(2 * np.pi * (u / (1 - .42 * bow)) * 3) * np.clip(u * 3, 0, 1) * np.clip(3 * (1.1 - u), 0, 1) * (.3 + .7 * bow)
            cord = thin * .5 * (1 + .7 * np.exp(-((a - edge) / (1.2 * thin)) ** 2))
            sheet = np.abs(before + deep - wave) - cord
            over = np.maximum(s, 0) - .6 * thick            # a little into both lips
            o = np.minimum(o, self._round(self._round(np.float32(sheet), np.float32(a - edge), np.float32(cord)), np.float32(np.maximum(over, -a)), np.float32(.3 * thin)))
        return o

    def _along2(self, name, x, least):
        """A number, one a point of the upper line, or a pair of these, by place along both edges."""
        if isinstance(x, np.ndarray) and x.shape == (2, self._N):
            return x
        two = list(x) if isinstance(x, (tuple, list)) and len(x) == 2 else [x, x]
        o = []
        for i, (y, s) in enumerate(zip(two, self._share)):
            y = _numbers("opening", name, y)
            if y.shape not in ((), (self._many[0],), (self._many[i],)) or not ((y >= least) & (y <= 1e6)).all():
                raise Wrong(f"opening: {name} is {y.shape}, and it is one number, {'over 0' if least else '0 or more'}, one for each of the {self._many[i]} points of the edge, or a pair of these, (upper, lower)")
            o.append(np.full(self._N, float(y)) if not y.ndim else np.interp(s / s[-1], np.linspace(0, 1, len(y)), y[::-1] if i and self._turned and len(y) == self._many[1] and isinstance(x, (tuple, list)) else y))
        return np.array(o)

    def _profile(self, name, q, fade):
        """How high the skin rises by place along and by metres from the edge: a smooth line through what is given, no higher between two of them than the higher."""
        if not len(q):
            return None
        try:
            alike = [not np.ndim(k[0]) for k in q]
            at, high = ([self._along2(name, k, -1e6)[0] for k in y] for y in zip(*q))
        except (TypeError, ValueError):
            raise Wrong(f"opening: {name} is [(metres from the edge, metres high), ..]") from None
        # Folds gather towards a corner, where it is not said how far off each is along the way.
        t = np.linspace(-1, 1, self._N)
        near = np.where(fade[[0, -1]][(t > 0).astype(int)] > 0, 1, .45 + .55 * np.sqrt(np.maximum(1 - t * t, 0)))
        at, high = np.stack([x * near if k else x for x, k in zip(at, alike)], 1), np.stack(high, 1) * fade[:, None]
        if at.shape[1] < 2 or (at[:, 0] < 0).any() or (np.diff(at, axis=1) < -1e-12).any():
            raise Wrong(f"opening: {name} goes out from the edge: two or more of (metres from it, metres high), each further off than the one before it")
        far = float(at[:, -1].max())
        if not far > 0:
            raise Wrong(f"opening: {name} ends at the edge itself")
        # How wide its narrowest fold is, and how high: a mesh has to have cells for it.
        for i in range(1, at.shape[1] - 1):
            up = np.minimum(np.abs(high[:, i] - high[:, i - 1]), np.abs(high[:, i + 1] - high[:, i])) * ((high[:, i] - high[:, i - 1]) * (high[:, i + 1] - high[:, i]) < 0)
            m = len(up) // 2
            self.fine.append((float(at[m, i + 1] - at[m, i - 1]) / 2, float(up[m]), name))
        s = np.linspace(0, far, 257)
        wide = np.maximum(np.diff(at, axis=1), 1e-12 + 1e-6 * far)
        way = np.diff(high, axis=1) / wide
        both = way[:, :-1] * way[:, 1:]
        k = np.where(both > 0, 2 * both / np.where(both > 0, way[:, :-1] + way[:, 1:], 1), 0)
        k = np.c_[way[:, 0], k, np.zeros(len(at))]
        o = np.empty((len(at), 257), np.float32)
        for i in range(len(at)):
            j = np.clip(np.searchsorted(at[i], s, "right") - 1, 0, at.shape[1] - 2)
            u = np.clip((s - at[i, j]) / wide[i, j], 0, 1)
            o[i] = (1 + 2 * u) * (1 - u) ** 2 * high[i, j] + u * (1 - u) ** 2 * wide[i, j] * k[i, j] + u * u * (3 - 2 * u) * high[i, j + 1] - u * u * (1 - u) * wide[i, j] * k[i, j + 1]
        return o, far

    def _faces(self, p, least=.15):
        """How far a place lies on that side of the ball which looks out, 0 to 1."""
        to = p - self.ball[0].astype(p.dtype)
        to = to / np.maximum(np.linalg.norm(to, axis=-1, keepdims=True), 1e-12)
        w = np.clip((to @ self.front.astype(p.dtype) - least) / .35, 0, 1)
        return w * w * (3 - 2 * w)

    def _flat(self, p):
        """Places as (along, up) on the sheet."""
        q = _f64(p)
        flat = q @ np.stack([self.go, self.front], 1)
        t = _f64(strokes(np.float32(flat), [self.plan], where=True)[2])
        of = lambda x: x[i] * (1 - u) + x[i + 1] * u                # noqa: E731
        for left in (3, 2, 1, 0):          # to where it stands square on the sheet, which turns evenly and not from piece to piece
            i = np.minimum(t.astype(np.int64), self._N - 2)
            u = (t - i)[:, None]
            off = ((flat - of(self.plan)) * of(self.way)).sum(1)
            if left:
                t = np.clip(t + .8 * off / np.maximum(self.step[i + 1] - self.step[i], 1e-30), 0, self._N - 1)
        way = of(self.way)
        return np.stack([of(self.step[:, None])[:, 0] + off, q @ self.up, ((flat - of(self.plan)) * np.stack([-way[:, 1], way[:, 0]], 1)).sum(1) / np.maximum(np.linalg.norm(way, axis=1), 1e-30)], 1)

    def _edge(self, p):
        """How far places are from the edge, below 0 in the opening; where along it, in points of ours; how much of the upper side each is on; how far they are from it with how far before or behind it they lie; how far before it; and how far over from the lower edge to the upper, 0 to 1."""
        q = np.float32(self._flat(p))
        q, deep = q[:, :2], q[:, 2]
        d, _, t, _ = strokes(q, [self.edge[:self._N], self.edge[self._N:]], where=True)
        if not self.shut:
            on = outline(q, [np.concatenate([self.edge[:self._N], self.edge[self._N:][::-1]])]) < 0
            d = np.where(on, -d, d)
        x, z = self.mid.T
        if self.even:
            # By how far along it lies and not by the nearest place of an edge, which leaps over the hollow side of a bend; what is further off reaches a little further to the sides.
            half = (x[-1] - x[0]) / 2
            a = (q[:, 0] - x[0] - half) * half / (half + .5 * np.maximum(d, 0)) + x[0] + half
            t = np.interp(a, x, np.arange(self._N)).astype(np.float32)
        beyond = np.maximum(np.maximum(x[0] - q[:, 0], q[:, 0] - x[-1]), 1e-6 * self.long)
        w = np.clip(.5 + .5 * (q[:, 1] - np.interp(q[:, 0], x, z)) / beyond, 0, 1)
        w = (w * w * (3 - 2 * w)).astype(np.float32)
        low, high = (np.interp(t, np.arange(self._N), x) for x in (self.edge[self._N:, 1], self.edge[:self._N, 1]))
        v = np.clip((q[:, 1] - low) / np.maximum(high - low, 1e-6 * self.long), 0, 1)         # from the one edge over to the other: inside, w leaps from side to side
        deep = deep - self._by(self.depth, t, v)
        beyond = np.maximum(np.abs(deep) - self._by(self.slack, t, v), 0)
        return d, t, w, np.where(beyond > 0, np.hypot(np.maximum(d, 0), beyond), d), deep, v

    def _by(self, x, t, w):
        """A number of both edges at places."""
        i = np.arange(self._N)
        return (np.interp(t, i, x[0]) * w + np.interp(t, i, x[1]) * (1 - w)).astype(np.float32)

    def _drawn(self, q, g, near=1):
        """The skin at places near it as it is drawn along with the opening, without the cut: on the ball, and with what rises beside the edges; and what the cut takes of that."""
        s, t, w, far, before, _ = self._edge(q)
        skin = g
        thick = self._by(self.thick, t, w)
        deep = 1.1 * thick
        if self.ball:
            r = self.ball[1]
            lid = np.linalg.norm(q - self.ball[0].astype(q.dtype), axis=1).astype(np.float32) - r - thick
            # How thick the flesh lies over the lid is the same all the way in, so what stands before it, a snout, a brow, stays whole and is not hollowed.
            u = np.maximum(far, np.hypot(np.maximum(s, 0), np.maximum(lid - g - self._by(self.slack, t, w), 0)))
            u = np.clip((u - .12 * r) / max(self.reach - .12 * r, 1e-9), 0, 1)
            # Out to the ball it goes all over that; in to it only before it: beside the corners the ball falls away, and the skin does not.
            over = np.clip(.5 + (lid - g) / (.3 * r), 0, 1)
            u = (1 - u * u * (3 - 2 * u)) * (over * self._faces(q, .5) + (1 - over) * self._faces(q))
            u = np.minimum(u, 1)
            g = skin + near * (_melted(g + u * (lid - g), lid, .4 * r * (1 - u)) - skin)
            deep = np.clip(lid + thick - g + .1 * r, deep, np.maximum(.6 * r, deep))        # in the corners, where the skin leaves the ball, down to it
        flesh, i = g, np.minimum(t.astype(np.int32), self._N - 2)
        for h, x in zip(self.rise, (w, 1 - w)):
            if h:
                h, wide = h
                j = np.clip(far / wide * 256, 0, 256)
                e = np.minimum(j.astype(np.int32), 255)
                u, v = t - i, j - e
                g = g - near * x * ((h[i, e] * (1 - v) + h[i, e + 1] * v) * (1 - u) + (h[i + 1, e] * (1 - v) + h[i + 1, e + 1] * v) * u)
        # Its floor is a bowl, not a box; before a hollow it leads into that as a funnel does.
        fall = 2. if self.into is not None else 0. if self.ball else .5
        return s, thick, self._by(self.roll, t, w), np.minimum((g + deep + fall * np.maximum(-s, 0)) / (1 + fall ** 2) ** .5, self.bulge[np.minimum((t + .5).astype(np.int32), self._N - 1)] - before), flesh, g

    def _cut(self, p, d):
        lo, hi = self.first.min(0) - self.far, self.first.max(0) + self.far
        on = np.nonzero(((p > lo) & (p < hi)).all(1))[0]
        if len(on):
            off = strokes(p[on], [self.first])
            on, off = on[off < self.far], off[off < self.far]
        base, least = d, np.full(len(d), .8 * float(self.thick.min()), np.float32)
        if len(on):
            near = np.minimum((self.far - off) / (1.2 * float(self.thick.max())), 1)
            near = near * near * (3 - 2 * near)
            s, thick, roll, floor, flesh, g = self._drawn(p[on], d[on], near)
            base = d.copy()
            base[on], least[on] = flesh, least[on] + near * (.8 * thick - least[on])
            d[on] += near * (self._round(g, np.minimum(-s, np.minimum(floor, self.deep - off)), roll) - d[on])          # and not on and on where all skin is far
        if self.into is not None:
            k = np.nonzero(base < 0)[0]
            if len(k):
                h = _numbers("opening", "into", self.into(p[k]), np.float32)
                d[k] = self._round(d[k], -np.maximum(h, base[k] + least[k]), np.minimum(.3 * least[k], float(self.roll.max())))
        if self.webs and len(on):
            s, t, _, _, before, v = self._edge(p[on])
            thick = self._by(self.thick, t, v)
            w = self._web(p[on], s, t, v, before, thick)
            d[on] = _melted(d[on], w, np.float32(.5) * np.minimum(thick, 2 * min(x[2] for x in self.webs)))
        if self.ball:
            d = self._round(d, self.ball[1] - np.linalg.norm(p - self.ball[0].astype(p.dtype), axis=1).astype(np.float32), .1 * float(self.thick.min()))
        return d

    @staticmethod
    def _round(a, b, r):
        """What is in both a and b, its edge as round as r."""
        x, y = np.maximum(a + r, 0), np.maximum(b + r, 0)
        return np.minimum(np.maximum(a, b) + r, 0) + np.sqrt(x * x + y * y) - r

    def __call__(self, p):
        p = _places("opening", p)
        if p.ndim < 1 or p.shape[-1] != 3:
            raise Wrong(f"opening: p is {p.shape}, and places are (n, 3)")
        q = p.reshape(-1, 3)
        d = np.array(_numbers("opening", "f", self.f(q), np.float32))
        if d.shape != q.shape[:1]:
            raise Wrong(f"opening: f gave {d.shape} for {q.shape} places, and it is to be one number each")
        if self.mirror:         # both from the same skin, neither first: where they lie close the two stay alike
            a, b = self._cut(q, d.copy()) - d, self._cut(q * np.array([-1, 1, 1], q.dtype), d.copy()) - d
            d = d + np.maximum(np.maximum(a, b), 0) + np.minimum(np.minimum(a, b), 0)
        else:
            d = self._cut(q, d)
        return d.reshape(p.shape[:-1])

    def near(self, p):
        """edge, side, along at places p on or near the skin: metres from the edge, below 0 in the opening; 1 on the upper side, 0 on the lower; 0 .. 1 from the first corner to the last.
        For colours and wetness: red = edge < border. Far from it edge is large. With mirror=True of the nearer one."""
        p = _places("opening", p)
        q = p.reshape(-1, 3)
        if self.mirror:
            q = np.where((q[:, :1] < 0) != (self.middle[:, 0].mean() < 0), q * np.array([-1, 1, 1], q.dtype), q)
        _, t, w, d, *_ = self._edge(q)
        off = strokes(q, [self.first])
        return tuple(x.reshape(p.shape[:-1]) for x in (np.where(off > self.far, np.maximum(d, off), d), w, t / np.float32(self._N - 1)))

    def _stands(self, part=None):
        """Its two edges, or as they are when parted so, as places: (2, points of ours, 3)."""
        if part is None:
            e, deep = _f64(self.edge).reshape(2, self._N, 2), self.depth
        else:
            a, b, meet = self.whole
            z = b + meet * (a - b)
            e = np.stack([z + (a - z) * part[:, None], z + (b - z) * part[:, None]])
            e, deep = e[..., :2], e[..., 2]
        i = np.arange(self._N)
        o = []
        for x, d in zip(e, deep):
            m, w = (np.stack([np.interp(x[:, 0], self.step, y[:, j]) for j in (0, 1)], 1) for y in (self.plan, self.way))
            w /= np.linalg.norm(w, axis=1, keepdims=True)
            m = m + w * (x[:, :1] - np.clip(x[:, :1], 0, self.step[-1])) + np.stack([-w[:, 1], w[:, 0]], 1) * d[:, None]
            o.append(m[:, :1] * self.go + m[:, 1:] * self.front + self.up * x[:, 1:])
        o = np.stack(o)
        if self.ball:       # on the ball it goes round, and not straight across
            a, b, _ = self.whole
            t = np.stack([np.interp(x[:, 0], y[:, 0], i) for x, y in zip(e, (a, b))])
            far = np.linalg.norm(_f64(self._first3).reshape(2, self._N, 3) - self.ball[0], axis=2)
            to = o - self.ball[0]
            o = self.ball[0] + to / np.linalg.norm(to, axis=2, keepdims=True) * np.stack([np.interp(x, i, y) for x, y in zip(t, far)])[..., None]
        return o

    def to(self, m, part=None, hinge=None, turn=None, wide=None, goes=None):
        """How far each point of a finished mesh goes when it opens or shuts, (2, n, 3), half way and all the way: m.shapes["blink"] = lids.to(m, 0). The triangles and uv stay.
        m: a mesh, or places. part: 0 shut .., as when it was made, or another opening, the same one with its edges drawn elsewhere (a lip drawn up). Lids go round their ball.
        hinge=(x, y, z): a jaw turns there, turn= degrees, over 0 it opens; without turn= as far as part asks. The cheek behind the corners stretches.
        wide: how far from the edge the skin comes along, metres. goes="lower": all of m goes with the lower jaw, teeth and tongue; "upper": with the upper."""
        p = m.v if isinstance(m, Mesh) else _places("opening", m)
        if p.ndim != 2 or p.shape[1] != 3:
            raise Wrong(f"opening: to() is for a mesh or places (n, 3), not {p.shape}")
        if goes not in (None, "lower", "upper"):
            raise Wrong(f'opening: goes is "lower" or "upper", not {goes!r}')
        if part is None and (turn is None or hinge is None):
            raise Wrong("opening: to() is not told where to", "part=0 shuts it; hinge=(x, y, z), turn=20 opens a jaw")
        if self.mirror:
            low = (p[:, :1] < 0) != (self.middle[:, 0].mean() < 0)
            flip = np.where(low, [-1, 1, 1], 1)
            more = self._slit(m, _f64(p) * flip, part, hinge, turn, wide, goes)
            half, whole = (self._goes(_f64(p) * flip, k, part, hinge, turn, wide, goes, more) * flip for k in (.5, 1))
        else:
            more = self._slit(m, _f64(p), part, hinge, turn, wide, goes)
            half, whole = (self._goes(_f64(p), k, part, hinge, turn, wide, goes, more) for k in (.5, 1))
        return np.float32([half, whole])

    def _slit(self, m, p, part, hinge, turn, wide, goes):
        """How much further each rim of a mesh is to go than the line it was drawn by, (2, N), to lie on the other where it is shut: a mesh's own rim is round and has corners, and stands back from the line."""
        if part is None or isinstance(part, opening) or goes or not (self._along2("part", part, 0)[0] < .02).any():
            return 0
        if not isinstance(m, Mesh) or not len(m.f):
            return self.__dict__.get("_back", 0)        # lashes go as their lid does
        q, to = p + self._goes(p, 1, part, hinge, turn, wide, goes), self._stands(self._along2("part", part, 0)[0])
        mid, i = to.mean(0), np.arange(self._N)
        _, t, w, _, before, _ = self._edge(np.float32(p))
        high = (q - np.stack([np.interp(t, i, mid[:, k]) for k in range(3)], 1)) @ self.up
        thick = np.interp(t, i, self.thick.mean(0))
        near = np.flatnonzero(np.minimum(*(strokes(np.float32(p), [np.float32(x)]) for x in self._stands())) < .9 * thick)
        near = near[before[near] > -.6 * thick[near]]           # by its front: what lies behind it shuts nothing that is seen in a corner
        if len(near) < 20:
            return self.__dict__.get("_back", 0)
        f = m.f[np.isin(m.f, near).all(1)]
        far = float(np.median(np.linalg.norm(p[f[:, 0]] - p[f[:, 1]], axis=1))) if len(f) else 0
        step = np.linalg.norm(np.diff(mid, axis=0), axis=1).mean()
        n = max(self._N // max(int(np.ceil(1.2 * far / step)), 1), 4)         # a place for each edge of the mesh along the line
        cell = np.minimum((t[near] / self._N * n).astype(np.int64), n - 1)
        back = np.zeros((2, n))
        for side in (0, 1):
            on = (w[near] > .5) == (side == 0)
            low = np.full(n, np.inf)
            np.minimum.at(low, cell[on], high[near[on]] * (1 - 2 * side))
            got = np.isfinite(low)
            if got.sum() > n // 3:
                low = np.interp(np.arange(n), np.flatnonzero(got), low[got])
                back[side] = np.clip(np.maximum(low, np.maximum(np.r_[low[1:], low[-1]], np.r_[low[0], low[:-1]])) + .05 * thick.mean(), 0, thick.mean())
        self._back = np.stack([np.interp((i + .5) / self._N * n - .5, np.arange(n), x) for x in back])
        return self._back

    def _goes(self, p, much, part, hinge, turn, wide, goes, more=0):
        was = self._stands()
        if part is None:
            to = was
        elif isinstance(part, opening):
            to = part._stands()
        else:
            part = self._along2("part", part, 0)[0]
            to = self._stands(part)
            # Shut, the rims press on each other a little: walls that only just meet show a hair of light.
            press = was[0] - was[1]
            tall = np.linalg.norm(press, axis=1, keepdims=True)
            press *= np.clip(1 - part[:, None] * 20, 0, 1) * np.minimum(.12 * self.thick.mean(0)[:, None], .1 * tall) / np.maximum(tall, 1e-30)
            to = to + np.stack([-press, press])
            if np.ndim(more):
                to = to + np.stack([-more[0], more[1]])[..., None] * (self.up * np.clip(1 - part[:, None] * 20, 0, 1))
            if hinge is not None:       # the upper lip stays, the lower one comes
                to = np.stack([was[0], was[0] + to[1] - to[0]])
        s, t, w, _, before, over = self._edge(np.float32(p))
        w = np.where(s < 0, over, w)          # the wall in a corner, from lip to lip, folds between them
        i = np.arange(self._N)
        by = lambda x: np.stack([np.interp(t, i, x[0, :, k]) * w + np.interp(t, i, x[1, :, k]) * (1 - w) for k in range(3)], 1)          # noqa: E731
        thick = self._by(self.thick, t, w)
        if self.ball:       # along the lid, and how far out of it: a brow that hangs before it stays
            out = p - self.ball[0]
            r = np.maximum(np.linalg.norm(out, axis=1), 1e-30)
            lid = by(np.linalg.norm(was - self.ball[0], axis=2)[..., None] * [1, 1, 1])[:, 0]
            far = np.hypot(strokes(np.float32(self.ball[0] + out * (lid / r)[:, None]), [np.float32(x) for x in was]), np.maximum(r - lid - .5 * thick, 0))
        else:
            far = np.hypot(np.maximum(s, 0), np.maximum(np.abs(before) - 1.5 * thick, 0))
        o = p
        if hinge is not None:
            share, axis, h, lips = self._jaw(p, hinge, was)
            share = {None: share, "lower": np.ones(len(p)), "upper": np.zeros(len(p))}[goes]
            if turn is None:        # the lower lip, where it stands widest open, comes to where it is to be
                k = int(np.linalg.norm(was[0] - was[1], axis=1).argmax())
                a, b = (x - h - (x - h) @ axis * axis for x in (was[1, k], to[1, k]))
                turn = np.degrees(np.arctan2(np.cross(a, b) @ axis, a @ b))
            angle = np.radians(float(turn))
            o = h + _round_by(p - h, axis * (share * angle * much)[:, None])
            was = np.stack([h + _round_by(x - h, axis * (y * angle)[:, None]) for x, y in zip(was, lips)])
            if part is None or goes:
                return o - p
        elif goes:
            return np.zeros_like(p)
        if self.ball:
            c, r = self.ball
            a, b = ((x - c) / np.linalg.norm(x - c, axis=2, keepdims=True) for x in (was, to))
            axis = np.cross(a, b)
            sin = np.linalg.norm(axis, axis=2, keepdims=True)
            move = axis / np.maximum(sin, 1e-12) * np.arctan2(sin, (a * b).sum(2, keepdims=True))
            size = np.linalg.norm(move, axis=2) * r
        else:
            move = to - was
            size = np.linalg.norm(move, axis=2)
        # The rim goes whole, and what is further out less and less; where the skin is pushed together never so steep that it would fold.
        pushed = np.stack([((to[k] - was[k]) @ self.up) * (1 - 2 * k) for k in (0, 1)]) > 0
        long = np.maximum(max(self.reach, .25 * self.long * (not self.ball)) if wide is None else float(wide), 1.7 * size * pushed)
        u = np.clip((far - .5 * thick) / self._by(long, t, w), 0, 1)
        u = ((1 - u * u * (3 - 2 * u)) * much)[:, None]
        if self.ball:
            return o - p + _round_by(o - self.ball[0], by(move) * u) - (o - self.ball[0])
        return o - p + by(move) * u

    def _jaw(self, p, hinge, edges):
        """How much of the lower jaw's turn each place takes, 0 to 1; the way of its axis, over 0 it opens; the hinge; and the shares of the two edges."""
        try:
            h = _f64(hinge)
        except (TypeError, ValueError):
            h = np.zeros(0)
        if h.shape != (3,) or not np.isfinite(h).all():
            raise Wrong(f"opening: hinge is {hinge!r}, and it is a place (x, y, z) on the line the jaw turns about", "a little below and before the ear")
        middle = edges.mean(0)
        axis = _unit(middle[-1] - middle[0])
        front = middle.mean(0) - h
        front = _unit(front - front @ axis * axis)
        up = np.cross(axis, front)
        if up @ self.up < 0:
            up = -up
        else:
            axis = -axis
        flat = lambda x: ((x - h) @ front, (x - h) @ up)         # noqa: E731
        ahead, high = flat(middle)
        turn, off = np.arctan2(high, ahead), np.hypot(ahead, high)
        corner = (off[0] + off[-1]) / 2
        if not corner > .1 * self.long:
            raise Wrong(f"opening: hinge {np.round(h, 4).tolist()} lies at the corners of the mouth", "further back, a little below and before the ear")
        first, last = self.mid[0, 0], self.mid[-1, 0]

        def share(x):
            q = self._flat(np.float32(x))[:, 0]
            i = np.interp(q, self.mid[:, 0], np.arange(self._N))
            ahead, high = flat(x)
            r = np.hypot(ahead, high)
            tall = r * ((np.arctan2(high, ahead) - np.interp(i, np.arange(self._N), turn) + np.pi) % (2 * np.pi) - np.pi)
            smooth = lambda u: np.clip(u, 0, 1) ** 2 * (3 - 2 * np.clip(u, 0, 1))         # noqa: E731
            # Between the corners the lips part; beside and behind them one skin reaches from the one to the other.
            apart = smooth(np.minimum(q - first, last - q) / (.2 * (last - first))) * smooth((r - .75 * corner) / (.3 * corner))
            soft = .4 * corner * (1 - apart) + .004 * self.long
            return smooth(.5 - tall / (2 * soft)) * smooth(ahead / (.55 * corner))
        return share(p), axis, h, [share(x) for x in edges]

    def along(self, side, n, deep=0, at=0, ends=.04):
        """n places evenly along an edge, "upper" or "lower", as it is when parted so: at, out, away, (n, 3) each. deep: so far under the skin, on the wall; at: so far from the edge, on the skin.
        out: which way the skin looks there; away: from the opening's middle. ends: the share left free at each corner. At -x: * (-1, 1, 1)."""
        if side not in ("upper", "lower"):
            raise Wrong(f"opening: along takes \"upper\" or \"lower\", not {side!r}")
        k = np.linspace(ends, 1 - ends, int(n)) * (self._N - 1)
        i, of = np.arange(self._N), lambda x: np.stack([np.interp(k, i, x[:, j]) for j in range(x.shape[1])], 1)        # noqa: E731
        e = _f64(self.edge[:self._N] if side == "upper" else self.edge[self._N:])
        s = 1 if side == "upper" else -1
        e = of(e)
        w = np.stack([np.interp(e[:, 0], self.step, self.way[:, j]) for j in (0, 1)], 1)
        w /= np.linalg.norm(w, axis=1, keepdims=True)
        out = w[:, :1] * self.front - w[:, 1:] * self.go
        m = np.stack([np.interp(e[:, 0], self.step, self.plan[:, j]) for j in (0, 1)], 1)
        m += w * (e[:, :1] - np.clip(e[:, :1], 0, self.step[-1]))
        p, up = m[:, :1] * self.go + m[:, 1:] * self.front + self.up * (e[:, 1:] + s * at), np.broadcast_to(self.up, out.shape)
        # To the skin along the way out, as it is without the cut: from outside inward.
        full = 2 * float(self.thick.max()) + .35 * min(self.long, 1.5 * float(np.ptp(self.plan[:, 0])))
        t = np.linspace(full, -full, 400)
        q = np.float32(p[:, None] + out[:, None] * t[None, :, None]).reshape(-1, 3)
        d = self._drawn(q, np.array(_numbers("opening", "f", self.f(q), np.float32)))[5].reshape(len(p), -1)
        j, r = np.maximum((d < 0).argmax(1), 1), np.arange(len(p))
        y = t[j - 1] + (t[j] - t[j - 1]) * d[r, j - 1] / np.maximum(d[r, j - 1] - d[r, j], 1e-30)
        return p + out * (y - deep)[:, None], out, up * s


def _round_by(x, turn):
    """Places turned about 0, each by its own turn: an axis as long as the angle."""
    angle = np.linalg.norm(turn, axis=-1, keepdims=True)
    k = turn / np.maximum(angle, 1e-30)
    return x * np.cos(angle) + np.cross(k, x) * np.sin(angle) + k * (k * x).sum(-1, keepdims=True) * (1 - np.cos(angle))


def _levels(d, at):
    """The lines along which a grid of numbers is `at`, as places (column, row): each its points one behind another, and whether it closes."""
    in_, (h, w) = d < at, d.shape
    with np.errstate(all="ignore"):
        x, y = (at - d[:, :-1]) / (d[:, 1:] - d[:, :-1]), (at - d[:-1]) / (d[1:] - d[:-1])
    # A side of the grid by its number: those along the rows, then those along the columns. A square is crossed by its sides low, right, high, left.
    of = lambda i, j: np.stack([i * w + j, h * w + i * w + j + 1, (i + 1) * w + j, h * w + i * w + j], 1)
    k = in_[:-1, :-1] + 2 * in_[:-1, 1:] + 4 * in_[1:, 1:] + 8 * in_[1:, :-1]
    to = {}
    for case, ways in {1: [(3, 0)], 2: [(0, 1)], 3: [(3, 1)], 4: [(1, 2)], 5: [(3, 0), (1, 2)], 6: [(0, 2)], 7: [(3, 2)], 8: [(2, 3)], 9: [(2, 0)], 10: [(0, 1), (2, 3)], 11: [(2, 1)], 12: [(1, 3)], 13: [(1, 0)], 14: [(0, 3)]}.items():
        e = of(*np.nonzero(k == case))
        for a, b in ways:
            to.update(zip(e[:, a].tolist(), e[:, b].tolist()))
    back, left, o = set(to.values()), dict.fromkeys(to), []
    for start in [e for e in to if e not in back] + list(to):
        if start not in left:
            continue
        line = [start]
        while line[-1] in left:
            del left[line[-1]]
            line.append(to[line[-1]])
        e = np.array(line)
        up = e >= h * w
        i, j = (e % (h * w)) // w, (e % (h * w)) % w
        p = np.stack([j + np.where(up, 0, x[i, np.minimum(j, w - 2)]), i + np.where(up, y[np.minimum(i, h - 2), j], 0)], 1)
        o.append((p[:-1], True) if line[0] == line[-1] else (p, False))
    return o


def _cornered(p, round_, far=5):
    """A line walked over a grid with its corners back, which the squares of the grid cut off: where the ways before and behind meet."""
    n = len(p)
    if n < 2 * far + 3:
        return p
    i = np.arange(n) if round_ else np.arange(far, n - far)
    q = lambda k: p[(i + k) % n]
    a, b = q(-2) - q(-far), q(far) - q(2)
    turn = np.arctan2(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0], (a * b).sum(1))
    big, o, gone = np.abs(turn), {}, set()
    for k in np.argsort(-big):
        if big[k] < .6:
            break
        c = int(i[k])
        if any((c + s) % n in gone for s in range(-far, far + 1)):
            continue
        t = ((p[(c + far) % n] - p[(c - far) % n]) @ [b[k, 1], -b[k, 0]]) / (a[k] @ [b[k, 1], -b[k, 0]])
        at = p[(c - far) % n] + a[k] * t
        if np.linalg.norm(at - p[c]) < 3:
            gone |= {(c + s) % n for s in (-1, 0, 1)}
            o[c] = at
    return np.array([o.get(k, p[k]) for k in range(n) if k in o or k not in gone])


def _chart(outline, on):
    """Places of a sheet's own (u, v) as places of the form it lies on, a function; its lines in (u, v); and whether (u right, v up) looks out."""
    def shown(who, x):
        x = _numbers("sheet", who, x)
        if x.ndim == 2 and not (np.abs(x) <= 1e6).all():
            i, k = _first(~(np.abs(x) <= 1e6))
            raise Wrong(f"sheet: {who}[{i}, {k}] is {x[i, k]}")
        if x.ndim != 2 or x.shape[1] not in (2, 3) or len(x) < 2:
            raise Wrong(f"sheet: {who} is {x.shape}, and it is (k, 2), places in the u, v of what it lies on, or (k, 3), places on a mesh")
        return x
    if not isinstance(on, Mesh):
        if not callable(on):
            raise Wrong(f"sheet: on is a {type(on).__name__}", "a function of (n, 2) places u, v that gives (n, 3) metres, or a Mesh")

        def lay(q):
            p = np.asarray(on(q), np.float64)
            if p.shape != (len(q), 3):
                raise Wrong(f"sheet: on gave {p.shape} for {q.shape}, and it gives (n, 3) metres")
            return p

        def flat(who, x):
            x = shown(who, x)
            if x.shape[1] == 3:
                raise Wrong(f"sheet: {who} is {x.shape}, and with a function it is (k, 2), its u, v")
            return x
        return lay, flat, None
    m, three = on.right(), np.shape(outline[0])[-1:] == (3,)
    rays = lambda o, d, of: ask("rays", path=npz(o=np.float32(o), d=np.float32(np.broadcast_to(d, o.shape))), on=[of])["arrays"]
    if not three:
        if m.uv is None:
            raise Wrong("sheet: an outline (k, 2) on a mesh is in its uv, and it has none", "(k, 3): places on it")
        uv = _f64(m.uv).reshape(-1, 2)
        net, corner = Mesh(np.c_[uv, np.zeros(len(uv))].astype(np.float32), np.arange(len(uv)).reshape(-1, 3), _sure=True), _f64(m.v)[m.f]
        a, b, c = uv.reshape(-1, 3, 2).transpose(1, 0, 2)
        turn = (b - a)[:, 0] * (c - a)[:, 1] - (b - a)[:, 1] * (c - a)[:, 0]

        def lay(q):
            t = rays(np.c_[q, np.ones(len(q))], [0, 0, -1.], net)["face"].reshape(-1)
            d, e, r, k = b[t] - a[t], c[t] - a[t], q - a[t], np.where(turn[t], turn[t], np.nan)
            y, z = (r[:, 0] * e[:, 1] - r[:, 1] * e[:, 0]) / k, (d[:, 0] * r[:, 1] - d[:, 1] * r[:, 0]) / k
            return np.where((t >= 0)[:, None], corner[t, 0] * (1 - y - z)[:, None] + corner[t, 1] * y[:, None] + corner[t, 2] * z[:, None], np.nan)
        return lay, shown, bool(np.median(turn) > 0)
    x = np.concatenate([shown(f"outline {i}", y) for i, y in enumerate(outline)])
    mid = x.mean(0)
    near = ask("rays", path=npz(o=np.float32(x)), on=[m])["arrays"]
    n = np.linalg.svd(x - mid, full_matrices=False)[2][2]
    n = n if (near["n"] @ n).sum() > 0 else -n
    up = _f64([0, 0, 1]) if abs(n[2]) < .9 else _f64([0, 1, 0])
    up = _unit(up - n * (up @ n))
    base, high = np.stack([np.cross(up, n), up]), ((x - mid) @ n).max() + .25 * float(np.ptp(x, axis=0).max())

    def lay(q):
        r = rays(mid + q @ base + n * high, -n, m)
        return np.where((r["face"].reshape(-1) >= 0)[:, None], r["p"], np.nan).astype(np.float64)

    def flat(who, y):
        y = shown(who, y)
        if y.shape[1] == 2:
            raise Wrong(f"sheet: {who} is {y.shape}, and the outline is of places (k, 3): so is this")
        q = (y - mid) @ base.T
        off = np.linalg.norm(lay(q) - y, axis=1)
        if (bad := ~(off < .05 * float(np.ptp(x, axis=0).max()) + 1e-6)).any():
            i = int(bad.argmax())
            raise Wrong(f"sheet: {who}[{i}] {y[i].round(4).tolist()} is not on the mesh as one sees it from {n.round(2).tolist()}, where most of the outline is seen from" + (f": {off[i] * 1e3:.0f} mm off" if np.isfinite(off[i]) else ""),
                        "places on its skin; what goes far round a limb is drawn in u, v: a function on(u, v), or (k, 2) in the mesh's uv")
        return q
    return lay, flat, True


def sheet(outline, on, cell, lines=None, rim=(), mat="Body"):
    """An open sheet cut to an outline you draw, its triangles even, an edge exactly along every line: for plates, scales, straps, petals. outline: (k, 2), closed by itself, or a list:
    pieces and holes, in the u, v of on, your function of (n, 2) that gives (n, 3) metres, its front where u goes right and v up; or on=mesh, and (k, 3) places on it, or (k, 2) in its uv.
    cell: how long an edge is, metres. rim=[.002, .004]: lines at so many metres from the outline too, where a lip or groove of yours turns. lines={"crease": line, "groove": (line, .0004)}:
    lines of your own, and both sides of one at so many metres from it; they go straight between points (ra.curve), and end at the outline. s.at: u, v by point; s.lines: by name the edges (k, 2)
    along each, "rim" too. Then your relief, s.v += s.point_ways() * high[:, None], fewer(), plate()."""
    o = outline if isinstance(outline, (list, tuple)) and len(outline) and np.ndim(outline[0]) == 2 else [outline]
    lay, flat, out = _chart(o, on)
    if not (np.ndim(cell) == 0 and 0 < cell < 1e6):
        raise Wrong(f"sheet: cell is {cell!r}: metres, how long an edge is")
    lines = {} if lines is None else lines if isinstance(lines, dict) else {str(i): x for i, x in enumerate(lines if isinstance(lines, (list, tuple)) else [lines])}
    known = [("rim", [flat(f"outline {i}" if len(o) > 1 else "outline", x) for i, x in enumerate(o)], np.atleast_1d(_numbers("sheet", "rim", rim)), True)]
    for name, x in lines.items():
        beside = [y for y in x[1:]] if isinstance(x, tuple) and len(x) > 1 and all(np.ndim(y) == 0 for y in x[1:]) else []
        x = x[0] if beside else x
        x = x if isinstance(x, (list, tuple)) and len(x) and np.ndim(x[0]) == 2 else [x]
        known.append((str(name), [flat(f"lines[{name!r}]", y) for y in x], np.atleast_1d(_numbers("sheet", name, beside)), False))
    for name, _, far, _ in known:
        if far.size and not (far > 0).all():
            raise Wrong(f"sheet: {name} is at {far.tolist()}: metres from the line, over 0")
    every = np.concatenate(known[0][1])
    lo, hi = every.min(0), every.max(0)
    if not (hi > lo).all():
        raise Wrong("sheet: the outline lies on one line")
    # How long a step in u and in v is, all over it: first about, then on a grid as fine as its form asks.
    grid = lambda w, h: np.stack(np.meshgrid(np.linspace(lo[0], hi[0], w), np.linspace(lo[1], hi[1], h)), -1)

    def ways(w, h):
        p = lay(grid(w, h).reshape(-1, 2)).reshape(h, w, 3)
        return p, np.gradient(p, (hi[0] - lo[0]) / (w - 1), axis=1), np.gradient(p, (hi[1] - lo[1]) / (h - 1), axis=0)
    with np.errstate(all="ignore"), warnings.catch_warnings():
        warnings.simplefilter("ignore")
        p, a, b = ways(33, 33)
        by = np.array([np.nanmedian(np.linalg.norm(x, axis=-1)) for x in (a, b)])
        if not (by > 0).all() or not np.isfinite(by).all():
            raise Wrong("sheet: what it lies on has no size where the outline is" if np.isfinite(p).any() else "sheet: there is nothing where the outline is")
        size = (hi - lo) * by
        p, a, b = ways(*(np.clip(size / cell * 1.5, 33, 257).astype(int) | 1))
        metric = np.stack([(a * a).sum(-1) / by[0] ** 2, (a * b).sum(-1) / by.prod(), (b * b).sum(-1) / by[1] ** 2], -1)
        usual = np.nanmedian(metric, axis=(0, 1))
        metric = np.where(np.isfinite(metric).all(-1)[..., None], metric, usual)
        metric[..., [0, 2]] = np.maximum(metric[..., [0, 2]], 1e-4 * usual[[0, 2]])
        metric[..., 1] = np.clip(metric[..., 1], *(k * .999 * np.sqrt(metric[..., 0] * metric[..., 2]) for k in (-1, 1)))
    all_, is_, whose, gone = [], [], [], []

    def add(x, name, how):
        x = (x - lo) * by
        x = x[np.r_[True, np.linalg.norm(np.diff(x, axis=0), axis=1) > 1e-9 * size.max()]]
        if len(x) > 2 and np.linalg.norm(x[0] - x[-1]) < 1e-6 * size.max():
            x, how = x[:-1], how | 1
        if len(x) >= (3 if how & 1 else 2):
            all_.append(x), is_.append(how), whose.append(name)
        elif how & 2:
            raise Wrong(f"sheet: an outline has {len(x)} places, and it has three or more")
    for name, l, far, own in known:
        for x in l:
            add(x, name, 3 if own else 0)
    for name, l, far, own in known:
        if not far.size:
            continue
        step = max(min(cell / 2, np.diff(np.r_[0, np.unique(far)]).min() / 4), size.max() / 1200)
        w, h = np.maximum(np.ceil(size / step), 8).astype(int) + 1
        g = grid(w, h)
        q = lay(g.reshape(-1, 2))
        on_, line = np.isfinite(q).all(1), []
        for x in l:
            x = np.r_[x, x[:1]] if own else x
            k = np.maximum(np.ceil(np.linalg.norm(np.diff(x, axis=0) * by, axis=1) / step), 1).astype(int)
            i = np.repeat(np.arange(len(k)), k)
            y = lay(np.r_[x[i] + (x[i + 1] - x[i]) * ((np.arange(len(i)) - np.repeat(np.cumsum(k) - k, k)) / k[i])[:, None], x[-1:]])
            line.append(y[np.isfinite(y).all(1)])
        d = np.full(len(q), 1e9)
        line = [y for y in line if len(y) > 1]
        if line and on_.any():
            d[on_] = strokes(q[on_], line)
        for x in far:
            if own and not (globals()["outline"](g.reshape(-1, 2) * by, [y * by for y in l]) < 0)[d >= x].any():
                gone.append(f"within the outline no place is {x:g} m from it: no line of rim={x:g}")
            for p, round_ in _levels(d.reshape(h, w), float(x)):
                p = _cornered(p, round_) * (hi - lo) / [w - 1, h - 1] + lo
                add(np.r_[p, p[:1]] if round_ else p, name, 0)
    try:
        r = _job("sheet", [dict(at=np.concatenate(all_), first=np.cumsum([0] + [len(x) for x in all_]).astype(np.uint32), **{"is": np.uint8(is_)}, metric=metric)], cell=float(cell), box=[0., 0., *size.tolist()], uv=[*by.tolist(), *lo.tolist()])["arrays"]
    except Wrong as e:
        raise Wrong("sheet: " + e.why, "each line once, and none that runs along another" if "over each other" in e.why else e.fix) from None
    at, f = r["at"] / by + lo, r["f"].astype(np.int64)
    v = lay(at)
    if (bad := ~np.isfinite(v).all(1)).any():
        raise Wrong(f"sheet: at u, v {at[bad.argmax()].round(4).tolist()}, within the outline, there is nothing to lie on", "an outline within what it lies on")
    m = Mesh(v.astype(np.float32), f if out is not False else f[:, ::-1], mat=mat)
    of = np.array(whose, object)[r["of"].reshape(-1)]
    m.at, m.lines = at, {name: r["e"][of == name].astype(np.int64) for name, *_ in known}
    lost = [name for name, x in m.lines.items() if not len(x)]
    gone += [f"nothing of {', '.join(lost)} lies within the outline"] if lost else []
    gone += _crossed(known[0][1][0], at, f) if len(o) == 1 else []
    if gone:
        m.told = _shown({"wrong": [f"sheet: {x}" for x in gone]})
    return m


def _crossed(x, at, f):
    """What an outline that runs over itself leaves out, or why it is no four-sided thing, in words. A bow tie drawn in one line, with more places, comes as it is drawn."""
    x = x[:-1] if len(x) > 1 and (x[0] == x[-1]).all() else x
    turn = lambda a, b: a[..., 0] * b[..., 1] - a[..., 1] * b[..., 0]           # noqa: E731
    round_, got = abs(turn(x, np.roll(x, -1, 0)).sum() / 2), np.abs(turn(at[f[:, 1]] - at[f[:, 0]], at[f[:, 2]] - at[f[:, 0]])).sum() / 2
    if not (len(x) == 4 or round_ > 1.01 * got) or len(x) > 3000:
        return []
    a, b = x, np.roll(x, -1, 0)
    side = turn((b - a)[:, None], x[None] - a[:, None])                         # of each edge, on which side each place lies
    cuts = side * np.roll(side, -1, 1) < 0
    cuts &= cuts.T
    if not cuts.any():
        return []
    i, k = _first(cuts)
    t = side[k, i] / (side[k, i] - side[k, (i + 1) % len(x)])
    return [f"its outline crosses itself at {(a[i] + (b[i] - a[i]) * t).round(4).tolist()}, between its places {i} and {(i + 1) % len(x)}, and {k} and {(k + 1) % len(x)}" + (", so it comes as two triangles" if len(x) == 4 else
            f": what it goes round twice, {100 * (round_ / got - 1):.0f} % of the rest, is left open") + ". Fix: its places one after another along its edge, round it once"]


def outline(p, lines):
    """How far places p (.., 2) are from a drawn outline, below 0 inside, float32. lines: its points (k, 2), closed by itself, or a list of them: pieces, and holes in them."""
    p = _places("outline", p)
    _, lines, first = _strung("outline", lines, 2, 3)
    v = np.ascontiguousarray(np.concatenate(lines))
    return _summed("outline", p, [np.float32], lambda of, at, room, o: of.sums_outline(at, _c(v), _c(first), ctypes.c_uint32(len(lines)), room, o), room=len(v), wide=(2,))[0]


def balls(p, at, r, turn=None, melt=0, where=False):
    """About how far places p (.., 3) are from balls and ellipsoids, below 0 inside, float32. at: their middles, (m, 3) or one; r: one number, (3,) half axes, or for each, (m, 1)
    or (m, 3); turn: degrees about x, then y, then z, (3,), or (3, 3), its columns the ball's own axes, or one of these each; melt: metres in which each flows into those before it, or one each.
    where=True: d, which: the nearest one's number too."""
    p = _places("balls", p)
    at, r = np.atleast_2d(_numbers("balls", "at", at)), _numbers("balls", "r", r)
    m = len(at)
    if at.ndim != 2 or at.shape[1] != 3 or not m or not (np.abs(at) <= 1e9).all():
        raise Wrong(f"balls: at is {at.shape}, and middles are (m, 3), numbers no larger than 1e9")
    if m == 3 and r.shape == (3,):
        raise Wrong("balls: r is (3,), and there are three balls: it may be one a ball, or half axes", "(3, 1), one a ball, or (3, 3), half axes of each")
    r = r[:, None] if r.shape == (m,) and m > 1 else r
    if r.shape not in ((), (1,), (3,), (1, 3), (m, 1), (m, 3)) or not ((r >= 1e-9) & (r <= 1e9)).all():
        raise Wrong(f"balls: r is {r.shape}, over 0, and it is one number, (3,), ({m}, 1) or ({m}, 3)")
    at, r = np.ascontiguousarray(at), np.ascontiguousarray(np.broadcast_to(r, (m, 3)))
    if turn is not None:
        turn = _numbers("balls", "turn", turn)
        square = turn.shape[-2:] == (3, 3) and np.allclose(np.swapaxes(turn, -1, -2) @ turn, np.eye(3), atol=1e-3)
        if turn.shape in ((3,), (m, 3)) and not square and np.isfinite(turn).all() and (turn.shape != (3, 3) or np.abs(turn).max() > 1.001 or not turn.any()):
            turn = np.stack([_matrix(q, 0)[:3, :3] for q in np.atleast_2d(_quat(turn))]).reshape(turn.shape[:-1] + (3, 3))
        if turn.shape not in ((3, 3), (m, 3, 3)) or not np.allclose(np.swapaxes(turn, -1, -2) @ turn, np.eye(3), atol=1e-3):
            raise Wrong(f"balls: turn is {turn.shape}, and it is degrees about x, then y, then z, (3,) or ({m}, 3); or (3, 3) or ({m}, 3, 3), three ways square to each other, each 1 long", "turn=(0, 0, 30)")
        turn = np.ascontiguousarray(np.broadcast_to(turn, (m, 3, 3)))
    melt = _melts("balls", melt, m, "balls")
    o = _summed("balls", p, [np.float32, np.int32] if where else [np.float32], lambda of, x, room, d, w=None: of.sums_balls(x, _c(at), _c(r), _c(turn), ctypes.c_uint32(m), _c(melt), room, d, w), room=m, wide=(3,))
    return tuple(o) if where else o[0]


class _Melted:
    """melt() of two functions: again a function of places."""
    def __init__(self, a, b, r):
        self.a, self.b, self.r = a, b, r

    def _three(self, p, plain=False):
        """a, b and r at p; plain: what is asked beside a place only for which way it runs, for which a rounded field need not look round itself again."""
        o = []
        for name, x in (("a", self.a), ("b", self.b), ("r", self.r)):
            y = x._plain(p) if plain and isinstance(x, _Melted) else x(p) if callable(x) else x
            y = _numbers("melt", name, y, np.float32)
            if y.shape != p.shape[:-1] and (name != "r" or y.size != 1):
                raise Wrong(f"melt: {name} gave {y.shape} for {p.shape} places, and it is to be one number each")
            o.append(y)
        return o

    def _plain(self, p):
        return _melted(*self._three(p, True))

    @staticmethod
    def _beside(name, f, at, p):
        """One of the two at places beside those asked for. One that hands out numbers worked out before knows none there."""
        why = None
        try:
            y = _numbers("melt", name, f._plain(at) if isinstance(f, _Melted) else f(at), np.float32)
            if y.shape == at.shape[:-1]:
                return y
            why = f"gave {y.shape} for them"
        except (ValueError, IndexError) as e:
            if isinstance(e, Wrong) or len(at) == len(p):
                raise
            why = f"said: {e}"
        raise Wrong(f"melt: {name} is asked at other places than yours too, {len(at)} beside them to see which way it runs, and {why}: it holds numbers worked out before for your {len(p)}",
                    "let it work all out from the p it is given; or melt the ready numbers themselves, ra.melt(da, db, r)") from None

    def __call__(self, p):
        p = _places("melt", p)
        if not p.ndim or p.shape[-1] not in (2, 3):
            raise Wrong(f"melt: p is {p.shape}, and places are (n, 2) or (n, 3)")
        a, b, r = self._three(p)
        k = np.broadcast_to(r, a.shape)
        near = np.nonzero(np.abs(a - b) < k)
        if len(near[0]):
            # Which way each runs, by four places r / 2 off: so far, that an edge of a or b moves the answer slowly and leaves no step.
            q, far = p[near], k[near]
            # The four stand alike to the left and right, front and back: else the two halves of an even face were rounded unlike.
            w = 2 ** .5
            t = np.array([[w, 0, 1], [-w, 0, 1], [0, w, -1], [0, -w, -1]] if p.shape[-1] == 3 else [[1, 1], [1, -1], [-1, 1], [-1, -1]], p.dtype)
            at = (q + t[:, None] * (far * np.float32(.5 / 3 ** .5))[:, None]).reshape(-1, p.shape[-1])
            x, y = (np.moveaxis(np.tensordot(t, self._beside(n, f, at, p).reshape(4, -1), (0, 0)), 0, -1) for n, f in (("a", self.a), ("b", self.b)))
            both = np.maximum(np.einsum("ij,ij->i", x, y), 0)
            # 1e-6 of what two fields of metres have: of one that runs nowhere, in its middle, nothing is known.
            alike = both * both / (np.einsum("ij,ij->i", x, x) * np.einsum("ij,ij->i", y, y) + 1e-6 * (far * far * np.float32(16 / 12)) ** 2 + 1e-37)
            k = k.copy()
            x = np.maximum(1 - alike, 0)
            k[near] = far * (np.float32(1.2) * x / (np.sqrt(x) + np.float32(.2)))        # as sums/sums.c has it
        return _melted(a, b, k)


def melt(a, b, r):
    """Two fields flow into one, rounded in r metres where they meet at an angle. a and b are functions of places, as surface() takes them, and so is what comes back:
    limb = ra.melt(upper, lower, .01); d = limb(p); ra.surface(limb, ..). Where both run alike, two pieces of one limb at its joint, nothing swells. r may be a function too.
    One cut out of the other: hollow = ra.melt(lambda p: -a(p), b, r), and -hollow(p).
    Of two arrays, float32, by their numbers alone, which do not say how they run: min(a, b) - h**3 * r / 6, h = max(r - abs(a - b), 0) / r: it swells by r / 6 where they run alike."""
    if callable(a) or callable(b):
        for name, x in (("a", a), ("b", b)):
            if not callable(x):
                raise Wrong(f"melt: {name} is no function of places, and the other is", "both of them: ra.melt(lambda p: .., lambda p: .., r)(p)")
        if not callable(r) and not (np.ndim(r) == 0 and 0 <= r <= 1e9):
            raise Wrong(f"melt: r is {r if np.ndim(r) == 0 else np.shape(r)}, and it is metres, 0 or more, one number or a function of places")
        return _Melted(a, b, r)
    return _melted(a, b, r)


def smin(a, b, r):
    """The smaller of two, rounded in r metres: melt(), by the name everybody writes it under. Of two functions of places, limb = ra.smin(upper, lower, .01), it knows at what angle they meet, and no ring
    swells where one limb goes on in the other; of two arrays it is min(a, b) - h**3 * r / 6, as written by hand, and there it does."""
    return melt(a, b, r)


def smax(a, b, r):
    """The larger of two, rounded in r metres, arrays or functions of places: smax(body, lambda p: -hole(p), .004) is the body with the hole cut out of it, its edge round."""
    key = sys._getframe(1).f_code.co_filename, sys._getframe(1).f_lineno
    if callable(a) and callable(b):
        by = threading.local()

        def held(f):
            def less(p):
                x = f(p)
                if _cuts is not None and len(by.got) < 2:       # the first two answers are those for the places themselves
                    by.got.append(x)
                return -x
            return less
        o = melt(held(a), held(b), r)

        def cut(p):
            by.got = []
            x = -o(p)
            if _cuts is not None and len(by.got) == 2:
                _noted(key, *by.got, 0 if callable(r) else r)
            return x
        return cut
    if callable(a) or callable(b):
        raise Wrong(f"smax: {'b' if callable(a) else 'a'} is no function of places, and the other is", "both of them: ra.smax(lambda p: .., lambda p: .., r)(p)")
    if _cuts is not None:
        _noted(key, a, b, r)
    return -melt(-np.asarray(a), -np.asarray(b), r)


def _melted(a, b, r):
    x = [_numbers("melt", n, k, np.float32) for n, k in zip("abr", (a, b, r))]
    try:
        shape = np.broadcast_shapes(*(k.shape for k in x))
    except ValueError:
        raise Wrong(f"melt: a is {x[0].shape}, b {x[1].shape} and r {x[2].shape}: they are to be alike, or one number") from None
    o = np.empty(shape, np.float32)
    if o.size:
        x = [np.ascontiguousarray(k if k.size == 1 else np.broadcast_to(k, shape)) for k in x]
        of, threads = _sums()
        bad = of.sums_melt(*map(_c, x), (ctypes.c_uint32 * 3)(*(k.size > 1 for k in x)), ctypes.c_size_t(o.size), ctypes.c_uint32(threads), _c(o))
        if bad >= 0:
            i = tuple(int(k) for k in np.unravel_index(bad, shape))
            raise Wrong("melt: at {} a is {}, b {} and r {}: numbers, and r 0 or more".format(i, *(np.broadcast_to(k, shape)[i] if k.size > 1 else k.reshape(-1)[0] for k in x)))
    return o


def one_skin(parts, r=None, joints=None, fold=0, detail=.4):
    """Parts of a body, pushed into each other, as one closed skin: {"trunk": mesh, "thigh_l": mesh ..}. Only where they meet is it made anew, rounded and with even
    triangles; all else stays each part's own to the bit, with its uv, mats and looks.
    r: how round a joint is, metres (left out: half as thick as the thinner part is there); 0: an edge. fold: how deep a crease is left along it, metres.
    Each a number, or a function of places, (n, 3) to (n,). joints: what is otherwise for some, by names or patterns: {("thigh_*", "trunk"): .05,
    ("finger*", "finger*"): 0, "ear_*": {"r": .004, "fold": f}}; the last that fits counts. detail: how long an edge is there, of r.
    What it has besides a mesh: names, part (m,) which of them each triangle is; share("thigh_*") (n,), 0..1, how far each point is of those, for paint;
    mixed({name: numbers by its points}) those at the skin's points; hold(bones) weights; met, a list of the joints; seam {(a, b): (k, 2) points}."""
    names, ms = (list(parts), list(parts.values())) if isinstance(parts, dict) else ([f"part{i}" for i in range(len(parts))], list(parts))
    if not ms:
        raise Wrong("one skin needs parts")
    n, held = len(ms), [m.right() for m in ms]
    says = {"r": np.full((n, n), -1., np.float32), "fold": np.zeros((n, n), np.float32), "r_by": np.full((n, n), -1, np.int32), "fold_by": np.full((n, n), -1, np.int32)}
    by, at = [], np.concatenate([m.v for m in held])

    def put(what, x, where):
        if x is None:
            return
        if callable(x):
            y = np.asarray(x(at), np.float32)
            if y.shape != (len(at),) or not np.isfinite(y).all():
                raise Wrong(f"{what}: your function makes {y.shape} of places ({len(at)}, 3), and it is to make ({len(at)},), a number of metres for each")
            says[what + "_by"][where] = len(by)
            by.append(np.maximum(y, 0))
        elif isinstance(x, (int, float, np.number)) and 0 <= x < 1e6:
            says[what][where], says[what + "_by"][where] = x, -1
        else:
            raise Wrong(f"{what} is {x!r}, and it is metres, 0 or more, or a function of places")
    put("r", r, np.ones((n, n), bool))
    put("fold", fold, np.ones((n, n), bool))

    def fits(p):
        o = np.array([fnmatch.fnmatchcase(x, p) for x in names])
        if not o.any():
            raise Wrong(f"joints: no part is called {p!r}; there are {', '.join(names)}")
        return o
    for k, x in (joints or {}).items():
        a, b = (fits(k), np.ones(n, bool)) if isinstance(k, str) else (fits(k[0]), fits(k[1]))
        where = np.outer(a, b) | np.outer(b, a)
        x = x if isinstance(x, dict) else {"r": x}
        if set(x) - {"r", "fold"}:
            raise Wrong(f"joints: {k!r} has {', '.join(map(repr, set(x) - {'r', 'fold'}))}; it takes r and fold")
        for what, y in x.items():
            put(what, y, where)
    a = _job("onebody", [*(m._arrays("mat") for m in held), {**says, **({"by": np.concatenate(by)} if by else {})}], names=names, detail=float(detail), mats=[str(i) for i in range(max(len(m.mats) for m in held))])
    g, wrong = a["arrays"], []
    mats = list(dict.fromkeys(x for m in held for x in m.mats))
    part = g["part"].reshape(-1).astype(np.int64)
    to = np.array([[mats.index(m.mats[min(i, len(m.mats) - 1)]) for i in range(max(len(m.mats) for m in held))] for m in held])
    o = Skin(g["v"], g["f"].astype(np.int64), uv=g.get("uv"), mat=to[part, g["mat"].reshape(-1)], mats=mats, _sure=True)
    o.looks = {k: x for m in held for k, x in m.looks.items()}
    o.names, o.part, o.own = names, part, a["own"]
    none = lambda k, w, t: g[k].reshape(-1, w) if k in g else np.zeros((0, w), t)
    j, of = none("joint", 7, np.float32), none("joint_of", 2, np.uint32)
    o.met = [{"of": (names[of[i, 0]], names[of[i, 1]]), "r": float(x[0]), "thick": float(x[1]), "round": float(x[2]), "rings": int(x[3]), "at": x[4:7]} for i, x in enumerate(j)]
    line = none("seam", 3, np.uint32).astype(np.int64)
    o.seam = {x["of"]: line[line[:, 2] == i, :2] for i, x in enumerate(o.met)}
    rows, first = g["rows"].astype(np.int64), np.cumsum([0] + [len(m.v) for m in held])
    corners = np.concatenate([m.f + b for m, b in zip(held, first)])[rows[:, 2]]
    o._told = {"row": rows[:, :2], "corners": corners, "bary": g["share"], "near": none("near", 2, np.uint32).astype(np.int64), "far": none("far", 1, np.float32)[:, 0], "of": of.astype(np.int64),
               "r": j[:, 0], "thick": j[:, 1], "points": first, "own": o.own}
    if any(m.c is not None for m in held):
        o.c = np.rint(o.mixed({k: m._shades() if m.c is not None else np.full((len(m.v), 3), 255, np.uint8) for k, m in zip(names, held)})).astype(np.uint8)
    bare = [k for k, m in zip(names, held) if m.uv is None]
    if bare and len(bare) < n:
        wrong.append(f"uv: {', '.join(bare)} has none, so the one skin has none. Fix: uv for each part, or unwrap() the skin")
    gone = [i for i in range(n) if not (part == i).any()]
    if gone:
        wrong.append(f"{', '.join(names[i] for i in gone)}: wholly within the others, so nothing of it is in the skin. Fix: move it out, or leave it out")
    lone = [names[i] for i in none("lone", 1, np.uint32)[:, 0] if i not in gone]
    if lone and n - len(gone) > 1:
        wrong.append(f"{', '.join(lone)}: touches no other part, so it is in the mesh but apart. Fix: push it in, by about as much as its joint is round")
    for a_, b_, *at, far, out in none("ends", 7, np.float32):
        end = f"{names[int(a_)]}: its end comes out again in a hollow of {names[int(b_)]}, {far * 1000:.0f} mm of it at {[round(float(x), 3) for x in at]}"
        wrong.append(f"{end}. Left out of the skin, the hollow is whole" if out else f"{end}. Fix: let it end that much sooner, within the flesh")
    most = [x for x in o.met if x["r"] > 1.98 * x["thick"] > 0]
    if most:
        x = min(most, key=lambda x: x["thick"])
        wrong.append(f"r: {len(most)} of {len(o.met)} joints are rounder than their limb allows, as {x['of'][0]}-{x['of'][1]}, and made {x['r']:.3g} m, twice its {x['thick']:.3g} m from middle to skin. Fix: a smaller r=, in metres")
    o.told = _shown({"wrong": wrong} if wrong else {})
    if all(m.bones is not None and m.bones.names == held[0].bones.names for m in held) and held[0].bones is not None:
        o._hung(held[0].bones, {k: _dense(m.joints, m.weights, len(m.bones)) for k, m in zip(names, held)}, 1)
    return o


# ---- joints of a maker's own
_FINGERS = ("index", "middle", "ring", "little", "thumb")
_JOINTS = {"shoulder": "shoulder sh upperarm uparm humerus", "elbow": "elbow el elb lowerarm forearm lowarm", "wrist": "wrist wr hand", "hip": "hip thigh upperleg upleg femur",
           "knee": "knee kn calf shin lowerleg shank", "ankle": "ankle ank an foot", "toe": "toe toes ball", "index": "index", "middle": "middle", "ring": "ring", "little": "little pinky pinkie", "thumb": "thumb",
           "crown": "crown headtop vertex", "chin": "chin", "arm": "arm", "leg": "leg"}
_JOINTS = {w: k for k, ws in _JOINTS.items() for w in ws.split()}


def _way(x):
    return x / max(float(np.linalg.norm(x)), 1e-30)


def _between(a, b):
    return float(np.degrees(np.arctan2(np.linalg.norm(np.cross(a, b)), a @ b)))


def _jointed(who, given):
    """A maker's own dict of places as {(joint, side): (k, 3)}, the keys they had, and the names it does not know. Sides are l, r or none."""
    if not isinstance(given, dict) or not given:
        raise Wrong(f"{who} takes a dict of joints", '{"shoulder_l": (x, y, z), "elbow_l": .., "wrist_l": .., "index_l": [knuckle, joint, joint, tip], ..}')
    o, keys, odd = {}, {}, []
    for key, x in given.items():
        try:
            p = np.atleast_2d(np.asarray(x, np.float64))
        except (TypeError, ValueError):
            p = np.empty((0, 0))
        if p.ndim != 2 or p.shape[1] != 3 or not np.isfinite(p).all():
            raise Wrong(f"{who}: {key} is one place (x, y, z), or a list of them from joint to joint")
        # elbow_l, L_elbow, elbowL, LeftElbow, el.L, ("elbow", "l"), index_02_l
        words = [w.lower() for w in re.findall(r"[A-Z]?[a-z]+|[A-Z]+(?![a-z])|\d+", key if isinstance(key, str) else "_".join(map(str, key)) if isinstance(key, tuple) else str(key))]
        side = "".join({"l": "l", "left": "l", "r": "r", "right": "r"}.get(w, "") for w in words)
        rest = [w for w in words if w not in ("l", "left", "r", "right")]
        at = [int(w) for w in rest if w.isdigit()]
        name = _JOINTS.get("".join(w for w in rest if not w.isdigit()))
        if name is None or len(side) > 1 or len(at) > 1:
            odd.append(key)
            continue
        if at:                                                          # joint by joint
            o.setdefault((name, side), {})[at[0]] = p[0]
        elif name in ("arm", "leg"):
            for j, q in zip(("shoulder", "elbow", "wrist") if name == "arm" else ("hip", "knee", "ankle", "toe"), p):
                o[j, side] = q[None]
        else:
            o[name, side] = p
        keys[name, side] = key
    return {k: np.stack([x[i] for i in sorted(x)]) if isinstance(x, dict) else x for k, x in o.items()}, keys, odd


def _palm(J, side):
    """A hand's own ways: to the fingers, to the thumb's side, out of the palm, by where the fingers bend; None where it cannot be told."""
    have = [k for k in _FINGERS[:4] if (k, side) in J]
    if ("wrist", side) not in J or len(have) < 2:
        return None
    first, last = J[have[0], side], J[have[-1], side]
    x = _way(J["middle" if "middle" in have else have[0], side][0] - J["wrist", side][0])
    y = first[0] - last[0]
    y = _way(y - x * (x @ y))
    n = np.cross(x, y)
    curl = sum(float(np.cross(q[i + 1] - q[i], q[i + 2] - q[i + 1]) @ -y) / max(float(np.linalg.norm(q[i + 1] - q[i]) * np.linalg.norm(q[i + 2] - q[i + 1])), 1e-30)
               for q in (J[k, side] for k in have) for i in range(len(q) - 2))         # turning x to n is a turn about -y or y
    by_bend = 0 if abs(curl) < .3 else 1 if curl * float(np.cross(x, n) @ -y) > 0 else -1
    by_side = {"l": 1, "r": -1}.get(side, 0)
    return x, y, n * (by_bend or by_side or 1), by_bend, by_side


# What a grown body has and does, wide enough for the short, tall, lean, stout and old. Lengths: ANSUR 1988, 1774 men and 2208 women (upper arm 34.1 +- 1.7 and 31.2 +- 1.7 cm, lower arm 27.0
# and 24.3, hand 19.4 and 18.1, stature 175.6 and 162.9), measured from the shoulder's tip; and de Leva 1996 between the joints' middles (28.2 and 26.9; thigh 42.2, shank 43.4), so
# a range holds both ways of placing a shoulder or a hip. Fingers: Buryanov and Kotiuk 2010, X-rays of 66 hands. Elbows and knees: Soucie and others 2011 (CDC), 2 to 69 years: bent to 153,
# back to 7. Wrists 74 +- 6, 66 +- 5, to the little finger 28 to 39 +- 12, to the thumb 19 to 29 +- 11. Fingers 90, 100 and 70, thumbs 60 and 80: those are what a hand does by itself; pressed
# by what it holds it goes some 20 further.
_HUMAN = {"forearm": (.64, 1.12), "shank": (.78, 1.32), "leg": (1.15, 1.85), "trunk": (.68, 1.22), "shoulders": (.78, 1.65), "hand": (.55, .95), "hand to head": (.6, 1.08), "arm to height": (.26, .41), "leg to height": (.4, .56),
          "head to height": (.105, .19), "palm": (.7, 1.4), "middle bone": (.38, .9), "last bone": (.33, .95)}


def limbs(joints, mesh=None, height=None, scale=None):
    """What no human body has or does, of joints you give: {"shoulder_l": (x, y, z), "elbow_l", "wrist_l", "hip_l", "knee_l", "ankle_l", "toe_l", "index_l": [knuckle, joint, joint, tip], ..
    "thumb_l": [root, joint, joint, tip], "crown", "chin", .. "_r"}, only those you have, in any unit and frame. A line each, the worst first: lengths against each other, left against right,
    joints bent past their range, backwards or sideways; printed, and handed back as a list, empty when all is within. mesh: its trunk's depth too. height: from sole to crown.
    A creature's own lengths: scale={"forearm": 1.4, "hand": 2} times a human's."""
    J, _, odd = _jointed("limbs", joints)
    lines, h, scale = [], {k: np.array(x) for k, x in _HUMAN.items()}, dict(scale or {})
    for k, x in scale.items():
        if k not in h:
            raise Wrong(f"limbs: scale has no {k}", "one of " + ", ".join(h))
        h[k] = h[k] * float(x)
    known = {"spine", "chest", "pelvis", "root", "neck", "head", "clavicle", "heel", "eye", "nose", "belly", "waist", "collar", "body"}
    odd = [k for k in odd if not known & set(re.findall("[a-z]+", str(k).lower()))]
    if not J:
        raise Wrong(f"limbs knows none of the joints {', '.join(map(str, odd[:6]))}", "names like shoulder_l elbow_l wrist_l hip_r knee_r ankle_r index_l thumb_r")
    if odd:
        lines.append((9., f"{', '.join(map(str, odd[:6]))}: no name of a joint it knows, and not looked at. Fix: shoulder elbow wrist hip knee ankle toe index middle ring little thumb, with _l or _r"))
    size = lambda x: float(np.linalg.norm(x))       # noqa: E731
    said = lambda side: {"l": "left ", "r": "right "}.get(side, "")     # noqa: E731
    long, sides = {}, [s for s in ("l", "r", "") if any(k[1] == s for k in J)]
    one = lambda j, s: J[j, s][0] if (j, s) in J else None              # noqa: E731

    def out(what, x, of, why):
        """x against the range `of`; whether it was told."""
        lo, hi = h[of]
        if lo <= x <= hi:
            return False
        lines.append((x / hi - 1 if x > hi else lo / max(x, 1e-9) - 1, f"{what} is {x:.2f} of {why}, and a human's {lo:.3g} to {hi:.3g}"))
        return True

    def bent(what, x, lo, hi, how=""):
        if not lo <= x <= hi:
            lines.append((max(x - hi, lo - x) / 40, f"{what} is bent {abs(x):.0f} degrees{how}, and a human's goes to {abs(hi if x > hi else lo):.0f}"))

    for s in sides:
        for name, a, b in (("upper arm", "shoulder", "elbow"), ("forearm", "elbow", "wrist"), ("thigh", "hip", "knee"), ("shank", "knee", "ankle")):
            p, q = one(a, s), one(b, s)
            if p is not None and q is not None:
                long[name, s] = size(q - p)
                if long[name, s] < 1e-9:
                    lines.append((9., f"the {said(s)}{a} and {b} are at one place"))
                    del long[name, s]
    for name in ("upper arm", "forearm", "thigh", "shank"):
        if (name, "l") in long and (name, "r") in long:
            a, b = long[name, "l"], long[name, "r"]
            if max(a, b) / min(a, b) > 1.05:
                lines.append((max(a, b) / min(a, b) - 1.05, f"the left {name} is {a:.3g} long and the right {b:.3g}: a human's two differ by less than a twentieth"))
    # ---- the body's own ways, where both shoulders and hips are there: to its left, up, to its front
    mid = {j: (one(j, "l") + one(j, "r")) / 2 for j in ("shoulder", "hip") if one(j, "l") is not None and one(j, "r") is not None}
    body = None
    if len(mid) == 2 and size(mid["shoulder"] - mid["hip"]) > 1e-9:
        up = _way(mid["shoulder"] - mid["hip"])
        left = one("shoulder", "l") - one("shoulder", "r")
        left = _way(left - up * (up @ left))
        body = left, up, np.cross(left, up)
        feet = [_way(one("toe", s) - one("ankle", s)) @ body[2] for s in ("l", "r") if one("toe", s) is not None and one("ankle", s) is not None and size(one("toe", s) - one("ankle", s)) > 1e-9]
        if len(feet) == 2 and max(feet) < -.5:
            lines.append((8., "both feet point to the back of the body, as its _l and _r say where that is: left and right are exchanged. Its left is on your right when it looks at you, +X with its front to -Y"))
    wrong_way = []
    for s in sides:
        S, E, W, H, K, A, T = (one(j, s) for j in ("shoulder", "elbow", "wrist", "hip", "knee", "ankle", "toe"))
        who = said(s)
        u, f, t, c = (long.get((k, s)) for k in ("upper arm", "forearm", "thigh", "shank"))
        arm = u and f and out(f"the {who}forearm, {f:.3g} long,", f / u, "forearm", "the upper arm")
        if t and c:
            out(f"the {who}shank, {c:.3g} long,", c / t, "shank", "the thigh")
        if u and f and t and c and not arm:
            out(f"the {who}leg, hip to ankle, {t + c:.3g} long,", (t + c) / (u + f), "leg", "the arm to its wrist")
        if height:
            if u and f:
                out(f"the {who}arm to its wrist, {u + f:.3g} long,", (u + f) / height, "arm to height", "the height")
            if t and c:
                out(f"the {who}leg, hip to ankle, {t + c:.3g} long,", (t + c) / height, "leg to height", "the height")
        if u and f:
            a, b = _way(E - S), _way(W - E)
            bend = _between(a, b)
            bent(f"the {who}elbow", bend, 0, 160)
            side = b - a * (a @ b)
            if body and bend > 20 and a @ body[1] < -.82 and _way(side) @ body[2] < -.6:
                wrong_way.append((s, "elbow", bend))
        if t and c:
            a, b = _way(K - H), _way(A - K)
            bend = _between(a, b)
            bent(f"the {who}knee", bend, 0, 165)
            side = _way(b - a * (a @ b))
            if body and bend > 15:
                # Behind the thigh is where the back of a standing one goes as the hip turns it.
                down, axis = -body[1], np.cross(-body[1], a)
                back = -body[2]
                if a @ down > -.9:
                    back = back + np.cross(axis, back) + np.cross(axis, np.cross(axis, back)) / (1 + a @ down)
                if side @ back < -.4:
                    wrong_way.append((s, "knee", bend))
            if T is not None and bend > 30 and size(T - A) > 1e-9:
                foot = _way(T - A)
                foot = foot - b * (b @ foot)
                knee = a - b * (a @ b)
                if size(foot) > .5 and _between(foot, knee) > 80 and (s, "knee", bend) not in wrong_way:
                    lines.append((_between(foot, knee) / 80 - .5, f"the {who}knee looks {_between(foot, knee):.0f} degrees away from where its foot points, and a human's to about 50"))
    if len(wrong_way) > 1 and len(wrong_way) == sum(1 for s in sides for j in ("elbow", "knee") if (("upper arm", s) in long and ("forearm", s) in long if j == "elbow" else ("thigh", s) in long and ("shank", s) in long)):
        lines.append((8., "every elbow and knee bends backwards: left and right have changed places, or the front is the back"))
    else:
        lines += [(1 + b / 90, f"the {said(s)}{j} bends the wrong way, {b:.0f} degrees {'back' if j == 'elbow' else 'forward'}") for s, j, b in wrong_way]
    arms = [long["upper arm", s] for s in "lr" if ("upper arm", s) in long]
    if "shoulder" in mid and arms:
        w = size(one("shoulder", "l") - one("shoulder", "r"))
        out(f"from shoulder to shoulder, {w:.3g},", w / np.mean(arms), "shoulders", "an upper arm")
    if body and len([1 for s in "lr" if ("forearm", s) in long]) == len(arms) == 2:
        w = size(mid["shoulder"] - mid["hip"])
        out(f"from the shoulders down to the hips, {w:.3g},", w / (np.mean(arms) + np.mean([long["forearm", s] for s in "lr"])), "trunk", "an arm to its wrist")
    crown, chin = one("crown", ""), one("chin", "")
    head = size(crown - chin) if crown is not None and chin is not None else None
    if head and height:
        out(f"the head, chin to crown, {head:.3g},", head / height, "head to height", "the height")
    # ---- hands
    for s in sides:
        who, have = said(s), [k for k in _FINGERS if (k, s) in J and len(J[k, s]) > 1]
        ways = _palm(J, s)
        steps = {k: np.diff(J[k, s], axis=0) for k in have}
        for k in list(have):
            if min(map(size, steps[k])) < 1e-9:
                lines.append((9., f"two joints of the {who}{k} are at one place"))
                have.remove(k)
        for k in have:
            n = [size(x) for x in steps[k]]
            if len(n) == 3 and k != "thumb":
                for i, w in ((1, "middle bone"), (2, "last bone")):
                    out(f"the {w} of the {who}{k}, {n[i]:.3g},", n[i] / n[0], w, "its first")
            # Its joints but the first are hinges side by side: what one bends across the other is bent sideways.
            d = [_way(x) for x in steps[k]]
            a, b = [np.cross(d[i], d[i + 1]) for i in range(len(d) - 1)][:2] if len(d) > 2 else (None, None)
            if a is not None and min(size(a), size(b)) > .15:
                turn = _between(a, b)
                least = min(_between(d[0], d[1]), _between(d[1], d[2])) * abs(np.sin(np.radians(turn)))
                if least > (38 if k == "thumb" else 16):
                    lines.append((least / 30, f"the {who}{k} is bent sideways, {least:.0f} degrees, at a joint that is a hinge: its bends lie {turn:.0f} degrees across each other. Fix: all its points in one plane"))
        if ways is None:
            continue
        x, y, palm, by_bend, by_side = ways
        W, E = one("wrist", s), one("elbow", s)
        if by_bend and by_side and by_bend != by_side:
            other = {"l": "right", "r": "left"}[s]
            lines.append((5., f"the {who}hand is a {other} one, or its fingers bend backwards: thumb side, palm and fingers fit no {who}hand"))
        mine = "middle" if "middle" in have else None
        reach = size(J["middle", s][0] - W) if mine else None
        if mine and len(steps[mine]) == 3:
            finger = sum(map(size, steps[mine]))
            out(f"the {who}palm, wrist to knuckle, {reach:.3g},", reach / finger, "palm", "the middle finger")
            f = long.get(("forearm", s))
            whole = f and out(f"the {who}hand, {reach + finger:.3g} along the middle finger,", (reach + finger) / f, "hand", "the forearm")
            if head and not whole:
                out(f"the {who}hand, {reach + finger:.3g} along the middle finger,", (reach + finger) / head, "hand to head", "the head, chin to crown")
        if E is not None and size(W - E) > 1e-9:
            a = _way(W - E)
            bent(f"the {who}wrist", float(np.degrees(np.arctan2(-(a @ palm), a @ x))), -95, 95, " to the palm" if a @ palm < 0 else " back")
            across = -float(np.degrees(np.arcsin(np.clip(a @ y, -1, 1))))
            bent(f"the {who}wrist", across, -52, 38, " to the thumb's side" if across > 0 else " to the little finger's side")
            S = one("shoulder", s)
            if S is not None and by_side and _between(E - S, a) > 25:
                # Half way between palm up and palm down the thumb's side looks along the upper arm, to the shoulder.
                to = S - E
                to, thumb = to - a * (a @ to), y - a * (a @ y)
                if min(size(to), size(thumb)) > 1e-9 and _between(to, thumb) > 125 and size(thumb) > .6:
                    lines.append((_between(to, thumb) / 125 - .6, f"the {who}hand is turned {_between(to, thumb):.0f} degrees round its forearm from where the thumb's side looks up it, and a human's goes to about 90"))
        for k in have:
            d = [_way(v) for v in steps[k]]
            if k == "thumb":
                if len(d) == 3:
                    bent(f"the root of the {who}thumb", _between(d[0], x), 0, 95, " off the hand")
                    if d[0] @ palm < -.6:
                        lines.append((-float(d[0] @ palm), f"the root of the {who}thumb goes {np.degrees(np.arcsin(-float(d[0] @ palm))):.0f} degrees out at the back of the hand, and a human's to about 30"))
                    if _between(d[0], x) > 35 and d[0] @ y < -.45:
                        lines.append((-float(d[0] @ y), f"the root of the {who}thumb goes {np.degrees(np.arcsin(-float(d[0] @ y))):.0f} degrees across to the little finger, under the palm"))
                    bent(f"the middle joint of the {who}thumb", _between(d[0], d[1]), 0, 85)
                    bent(f"the last joint of the {who}thumb", _between(d[1], d[2]), 0, 105)
                continue
            root = float(np.degrees(np.arctan2(d[0] @ palm, d[0] @ x)))
            bent(f"the {who}{k} at its knuckle", root, -50, 110, "" if root > 0 else " back")
            aside_ = float(np.degrees(np.arcsin(np.clip(d[0] @ y, -1, 1))))
            bent(f"the {who}{k} at its knuckle", aside_, -42, 42, " sideways")
            for i, (lo, hi, w) in enumerate(((-35, 130, "middle"), (-40, 100, "last"))[:len(d) - 1]):
                b, axis = _between(d[i], d[i + 1]), np.cross(d[i], d[i + 1])
                along = _way(axis) @ _way(np.cross(x, palm))
                if b > 25 and abs(along) < .5:
                    if not any(f"the {who}{k} is bent sideways" in t for _, t in lines):
                        lines.append((b / 30, f"the {w} joint of the {who}{k} is bent {b:.0f} degrees sideways, and it is a hinge: it bends to the palm and no other way"))
                    continue
                b = b if along >= 0 else -b
                bent(f"the {w} joint of the {who}{k}", b, lo, hi, "" if b > 0 else " back")
    if mesh is not None and body:
        thin = _depth(mesh, mid, body, size(one("shoulder", "l") - one("shoulder", "r")))
        if thin:
            lines.append(thin)
    lines = [x for _, x in sorted(lines, key=lambda x: -x[0])]
    if lines:
        _shown({"wrong": ["limbs: " + x for x in lines]})
    return lines


def _depth(mesh, mid, body, wide):
    """How deep the trunk is from front to back between shoulders and hips, where that is less than any human's; None: it is not, or it cannot be told."""
    t, way, most, at = _f64(mesh.v)[mesh.f], body[2], None, None
    side, up = body[0], body[1]
    p = np.stack([t @ side, t @ up], -1)                                # along the line every triangle is flat
    for k in (.25, .4, .55, .7):
        o = mid["shoulder"] * (1 - k) + mid["hip"] * k
        q = p - [o @ side, o @ up]
        area = [q[:, i, 0] * q[:, (i + 1) % 3, 1] - q[:, i, 1] * q[:, (i + 1) % 3, 0] for i in range(3)]
        on = np.where(((area[0] >= 0) & (area[1] >= 0) & (area[2] >= 0)) | ((area[0] <= 0) & (area[1] <= 0) & (area[2] <= 0)))[0]
        whole = sum(a[on] for a in area)
        on, whole = on[abs(whole) > 1e-18], whole[abs(whole) > 1e-18]
        far = sum(area[i][on] * (t[on, (i + 2) % 3] @ way) for i in range(3)) / whole - o @ way
        far = far[abs(far) < wide]
        if not (far > 0).any() or not (far < 0).any():
            continue
        deep = float(far.max() - far.min())
        if most is None or deep < most:
            most, at = deep, k
    # ANSUR: chests 24 cm deep and waists 22 over shoulders 40 apart; the leanest hundredth 0.45.
    if most is not None and most < .37 * wide:
        return .37 * wide / max(most, 1e-9) - 1, f"the trunk is {most:.3g} deep {'at the chest' if at < .5 else 'at the waist'}, {most / wide:.2f} of the {wide:.3g} from shoulder to shoulder, and a human's is over .42"
    return None


def grasp(joints, r, on, limits=None, swing=None, press=.1):
    """Your own chains of joints closed round a mesh (or several): fingers round a haft, a tail round a branch. joints: {"wrist": p, "index": [knuckle, joint, joint, tip], .. "thumb": [..]} or any
    names, each a list from root to tip as it lies open or half closed. r: how thick the flesh is round the joints: a number, or by name a number or one for each point.
    Every joint bends about its own hinge (across the plane the chain is bent in; of a straight one, towards the mesh) until its flesh lies on the mesh, pressed in by `press` of its
    thickness, and not through what was closed before; the thumb last, its pad on the mesh or, where that is out of its reach as in a fist, on the fingers. With a wrist, a hand's limits
    hold; limits= (least, most) degrees for all joints but the root, or by name; swing= degrees the root may go to the sides, or by name. What comes back: joints, the same dict bent; up,
    by name (links, 3), which way the back of each bone looks, nails and creases by it; off, by name how far each link lies off the mesh, the thumb's off mesh or fingers, below 0 in it;
    was, the same before; bend, by name the degrees of each joint; palm, how far the bones from wrist to knuckles lie off; told."""
    J, keys, _ = _jointed("grasp", joints)
    given = {k: np.atleast_2d(np.asarray(x, np.float64)) for k, x in joints.items()}
    named = {v: k for k, v in keys.items()}
    chains = [k for k, p in given.items() if len(p) > 1]
    if not chains:
        raise Wrong("grasp: no chain of joints", '{"index": [knuckle, joint, joint, tip], ..}: 2 points and more, from the root to the tip')
    chains.sort(key=lambda k: named.get(k, ("",))[0] == "thumb")
    meshes = [on] if isinstance(on, Mesh) else list(on)

    def by(x, k, usual):
        if not isinstance(x, dict):
            return usual if x is None else x
        return x.get(k, x.get(named.get(k, ("",))[0], usual))
    asks, bends = [], {}
    middle = np.concatenate([m.v for m in meshes]).astype(np.float64)
    for k in chains:
        p, (kind, side) = given[k], named.get(k, (None, ""))
        d = [_way(x) for x in np.diff(p, axis=0)]
        if min(np.linalg.norm(np.diff(p, axis=0), axis=1)) < 1e-9:
            raise Wrong(f"grasp: two joints of {k} are at one place")
        thick = by(r, k, None)
        if thick is None:
            raise Wrong(f"grasp: r has nothing for {k}")
        thick = np.broadcast_to(np.asarray(thick, np.float64), (len(p),)).tolist()
        ways = _palm(J, side) if kind in _FINGERS else None
        turns = [np.cross(a, b) for a, b in zip(d, d[1:])]
        whole = sum(turns, np.zeros(3))
        if np.linalg.norm(whole) < .1:
            whole = np.cross(ways[0], ways[2]) if ways and kind != "thumb" else np.cross(d[0], middle[np.argmin(np.linalg.norm(middle - p.mean(0), axis=1))] - p.mean(0))
        whole, held = _way(whole), False
        if ways and kind == "thumb":
            # A thumb held open bends little, or back: its pad looks to the palm and to the fingers all the same.
            pad = np.cross(d[0], .75 * ways[2] - .6 * ways[1])
            if np.linalg.norm(pad) > .2 and (sum(_between(a, b) for a, b in zip(d, d[1:])) < 40 or whole @ _way(pad) < .5):
                whole, held = _way(pad), True
        hinge, now = [_way(whole - d[0] * (d[0] @ whole))], [0.]
        for i, t in enumerate(turns):
            h = _way(whole - d[i] * (d[i] @ whole)) if held or np.linalg.norm(t) <= .1 else _way(t)
            if held:
                hinge.append(h)
                now.append(float(np.degrees(np.arctan2(t @ h, d[i] @ d[i + 1]))))
                continue
            back = h @ whole < 0
            hinge.append(-h if back else h)
            now.append(_between(d[i], d[i + 1]) * (-1 if back else 1))
        few = by(limits, k, None)
        if few is not None:
            lo, hi = np.broadcast_to(np.asarray(few, np.float64), (len(d), 2)).T
        elif ways:
            now[0] = _between(d[0], ways[0]) if kind == "thumb" else float(np.degrees(np.arctan2(d[0] @ ways[2], d[0] @ ways[0])))
            lo, hi = _f64([(now[0] - 45, now[0] + 45), (0, 60), (0, 80)] if kind == "thumb" else [(-20, 95), (0, 112), (0, 80)]).T
        else:
            lo, hi = _f64([(-60, 100)] + [(0, 100)] * (len(d) - 1)).T
        lo, hi = (np.resize(x, len(d)) if len(x) > len(d) else np.r_[x, np.full(len(d) - len(x), x[-1])] for x in (lo, hi))
        now = _f64(now)
        # What is bent past its limit already comes back to it.
        asks.append({"at": p.tolist(), "r": thick, "hinge": np.stack(hinge).tolist(), "lo": (lo - now).tolist(), "hi": (hi - now).tolist(), "over": kind == "thumb",
                     "swing": float(by(swing, k, 40. if kind == "thumb" else 0.)), "roll": 50. if kind == "thumb" else 0.})
        bends[k] = now
    still = []
    for k in chains:
        kind, side = named.get(k, (None, ""))
        if kind in _FINGERS[:4] and ("wrist", side) in J:
            thick = asks[chains.index(k)]["r"][0]
            still.append({"at": [J["wrist", side][0].tolist(), given[k][0].tolist()], "r": [thick, thick]})
    a = _job("grasp", [m._arrays() for m in meshes], chains=asks, still=still, press=press)["arrays"]
    o = types.SimpleNamespace(joints=dict(joints), up={}, off={}, was={}, bend={}, palm=float(a["still"].min()) if "still" in a else None, told=[])
    at = link = 0
    for i, k in enumerate(chains):
        n, thick = len(given[k]), _f64(asks[i]["r"])
        o.joints[k] = a["p"][at:at + n].astype(np.float64)
        o.off[k], o.was[k], o.bend[k] = (a[x].reshape(-1)[link:link + n - 1].astype(np.float64) for x in ("off", "was", "turn"))
        o.up[k] = a["up"][link:link + n - 1].astype(np.float64)
        o.bend[k] = o.bend[k] + bends[k]
        at, link = at + n, link + n - 1
        least = o.off[k].min()
        if (o.off[k][1:].min() if asks[i]["over"] and n > 2 else least) > .5 * thick.max():
            o.told.append(f"grasp: {k} does not reach it: {o.off[k].min() if n < 3 else o.off[k][1:].min():.3g} off where it comes nearest. Fix: the hand or root nearer, or higher limits=")
        if least < -.4 * thick.max():
            o.told.append(f"grasp: {k} still lies {-least:.3g} deep in it. Fix: its root further off")
    if o.told:
        _shown({"wrong": o.told})
    return o


def _most(j, w):
    """Of many bones a point, some of them named twice, the four that hold it most."""
    j, w = j.copy(), w.copy()
    for a in range(j.shape[1]):
        for b in range(a):
            same = (j[:, a] == j[:, b]) & (w[:, b] > 0)
            w[same, b] += w[same, a]
            w[same, a] = 0
    best = np.argsort(-w, 1)[:, :4]
    j, w = np.take_along_axis(j, best, 1), np.take_along_axis(w, best, 1)
    return j, w / np.maximum(w.sum(1, keepdims=True), 1e-9)


def _dense(j, w, bones):
    o = np.zeros((len(j), bones), np.float32)
    np.add.at(o, (np.arange(len(j))[:, None], np.asarray(j, np.int64)), w)
    return o


def _soft(x):
    x = np.clip(x, 0, 1)
    return x * x * (3 - 2 * x)


class Skin(Mesh):
    """What one_skin() gives: a Mesh that knows of what part each of its points is."""
    _chains, _first = {}, {}

    def _shares(self, wide):
        """Of each row (a point, a part near it) the share. wide: by joint, how far along the skin the other part is still felt."""
        t, n = self._told, len(self.names)
        row, near = t["row"], t["near"]
        key = row[:, 0] * n + row[:, 1]
        order = np.argsort(key)
        at = lambda p, q: order[np.searchsorted(key[order], p * n + q)]
        o = np.zeros(len(row))
        o[np.r_[True, row[1:, 0] != row[:-1, 0]]] = 1            # the first of each point is its own part
        if len(near):
            half = .5 * (1 - _soft(t["far"] / np.maximum(wide[near[:, 1]], 1e-9)))
            by, a, b = half / (1 - half), *(at(near[:, 0], t["of"][near[:, 1], k]) for k in (0, 1))
            for _ in range(3):                                    # over one joint to the next
                was = o.copy()
                np.maximum.at(o, b, was[a] * by)
                np.maximum.at(o, a, was[b] * by)
        return o / np.bincount(row[:, 0], o, len(self.v))[row[:, 0]]

    def share(self, *parts):
        """How far each point is of those parts, names or patterns: 0 to 1, half on the line of a joint."""
        if not hasattr(self, "_paint"):
            self._paint = self._shares(2.1 * self._told["r"])
        yes = np.array([any(fnmatch.fnmatchcase(x, p) for p in parts) for x in self.names])
        if not yes.any():
            raise Wrong(f"no part is called {', '.join(map(repr, parts))}; there are {', '.join(self.names)}")
        row = self._told["row"]
        return np.bincount(row[:, 0], self._paint * yes[row[:, 1]], len(self.v))

    def mixed(self, by, _shares=None):
        """Numbers each part has at its own points, {name: (points,) or (points, k)}, at the points of the skin, one running into the next over a joint."""
        t = self._told
        if set(self.names) - set(by):
            raise Wrong(f"mixed: nothing is given for {', '.join(x for x in self.names if x not in by)}")
        for k, a, b in zip(self.names, t["points"], t["points"][1:]):
            if len(by[k]) != b - a:
                raise Wrong(f"mixed: {k} has {b - a} points, and {len(by[k])} numbers are given")
        self.share("*")
        x, w = np.concatenate([np.asarray(by[k], np.float64) for k in self.names]), self._paint if _shares is None else _shares
        y = np.einsum("nk,nk...->n...", t["bary"], x[t["corners"]])
        o = np.zeros((len(self.v), *y.shape[1:]))
        np.add.at(o, t["row"][:, 0], y * w.reshape(-1, *[1] * (y.ndim - 1)))
        return o

    def hold(self, bones, by=None, wide=1):
        """A copy with bones, each point held by its part's, and by both over a joint as wide as the limb is thick there (wide: times that). by: {part or pattern:
        its bone, or several, one after another along it}; left out, a part's bone has its name."""
        of = {}
        for k in self.names:
            is_ = next((x for p, x in reversed((by or {}).items()) if fnmatch.fnmatchcase(k, p)), k)
            of[k] = [is_] if isinstance(is_, str) else list(is_)
            for b in of[k]:
                if b not in bones.names:
                    raise Wrong(f"hold: {k} is to hang on {b!r}, and there is no such bone", f"by={{{k!r}: one of {', '.join(bones.names)}}}")
        t, weights = self._told, {}
        for k, a, b in zip(self.names, t["points"], t["points"][1:]):
            w = np.zeros((b - a, len(bones)), np.float32)
            w[:, bones.names.index(of[k][0])] = 1
            weights[k] = w
        o = self.copy()
        o._chains, o._first = {}, {}
        for i, k in enumerate(self.names):
            o._first.setdefault(bones.names.index(of[k][0]), []).append(i)
        # Along a part of several bones: from one to the next where that begins, over as much as the part is thick there.
        for k, chain in of.items():
            if len(chain) < 2:
                continue
            i, at = [bones.names.index(x) for x in chain], _f64([bones.at[bones.names.index(x)] for x in chain])
            rows = t["row"][:, 1] == self.names.index(k)
            p, rest = self.v[t["row"][rows, 0]].astype(np.float64), np.ones(rows.sum())
            all_ = np.zeros((len(p), len(chain)))
            end = p[np.argmax(((p - at[-1]) @ (at[-1] - at[-2])))]
            for q in range(1, len(chain)):
                there = at[q + 1] if q + 1 < len(chain) else end
                way = _one(_one(at[q] - at[q - 1]) + _one(there - at[q]))
                s = (p - at[q]) @ way
                close = np.argsort(abs(s))[:max(8, len(s) // 20)]
                thick = np.median(np.linalg.norm(np.cross(p[close] - at[q], way), axis=1))
                on = _soft(.5 + s / (2 * max(.9 * wide * thick, 1e-9)))
                all_[:, q - 1] += rest * (1 - on)
                rest = rest * on
            all_[:, -1] += rest
            o._chains[k] = rows, i, all_
        o._hung(bones, weights, wide)
        return o

    def _hung(self, bones, weights, wide):
        t = self._told
        w = self._shares(np.maximum(.9 * wide * t["thick"], 1.05 * t["r"]))
        o = np.zeros((len(self.v), len(bones)), np.float32)
        x = np.concatenate([weights[k] for k in self.names])
        y = np.einsum("nk,nkj->nj", t["bary"], x[t["corners"]])
        for rows, i, all_ in self._chains.values():
            y[rows] = 0
            y[np.ix_(rows, i)] = all_
        np.add.at(o, t["row"][:, 0], y * w[:, None])
        for b, up, way, close, half in self._turns(bones, wide):
            # Skin beside a joint but behind the place its bone turns about goes with the bone before.
            most = np.maximum(_soft(.5 + ((self.v - bones.at[b]) @ way) / (2 * half)), 1 - close)
            over = np.maximum(o[:, b] - most, 0)
            o[:, b] -= over
            o[:, up] += over
        best = np.argsort(-o, 1, kind="stable")[:, :4]
        best = np.concatenate([best, np.zeros((len(best), 4 - best.shape[1]), best.dtype)], 1) if best.shape[1] < 4 else best
        w = np.take_along_axis(o, best, 1)
        w[:, min(4, len(bones)):] = 0
        self.bones, self.weights = bones, w / np.maximum(w.sum(1, keepdims=True), 1e-9)
        self.joints = best


    def _turns(self, bones, wide):
        """Of each bone that begins where a part does: itself, the bone before, which way it goes on, how near each point is to its joints (0..1), half its width."""
        t = self._told
        for b, parts in self._first.items():
            up = int(bones.up[b])
            mine = np.isin(np.arange(len(self.names)), parts)
            js = np.flatnonzero(mine[t["of"]].sum(1) == 1)
            if up < 0 or not len(js):
                continue
            rows = np.isin(t["near"][:, 1], js)
            p, j, far = t["near"][rows, 0], t["near"][rows, 1], t["far"][rows]
            size = np.array([x["round"] for x in self.met])[j] / 6
            reach = np.zeros(len(t["of"]))
            np.maximum.at(reach, j, far)
            end = np.minimum(2 * size, .95 * reach[j])
            close = np.zeros(len(self.v))
            np.maximum.at(close, p, 1 - _soft(2 * far / np.maximum(end, 1e-9) - 1))
            own = np.unique(t["row"][mine[t["row"][:, 1]], 0])
            at = _f64(bones.at[b])
            way = _one(_one(at - bones.at[up]) + _one(self.v[own].mean(0) - at))
            q = self.v[own]
            s = (q - at) @ way
            few = np.argsort(abs(s))[:max(8, len(s) // 20)]
            thick = np.median(np.linalg.norm(np.cross(q[few] - at, way), axis=1))
            yield b, up, way, close, max(.9 * wide * thick, 1e-9)


# ---- a face of a maker's own
_SPOTS = {"eye": "eye pupil eyeball iris", "inner": "inner innereye eyeinner innercorner eyeinnercorner innereyecorner endocanthion", "outer": "outer outereye eyeouter outercorner eyeoutercorner outereyecorner exocanthion",
          "root": "root noseroot nasion sellion", "tip": "tip nosetip nose pronasale", "base": "base nosebase subnasale", "mouth": "mouth mouthcorner corner lipcorner cheilion", "lip": "lip lips lipmiddle midlip mouthmiddle mouthmid stomion",
          "chin": "chin menton", "jaw": "jaw jawcorner jawangle gonion", "cheek": "cheek cheekbone zygion", "ear": "ear earhole tragus tragion", "crown": "crown headtop vertex", "back": "back headback occiput"}
_SPOTS = {w: k for k, ws in _SPOTS.items() for w in ws.split()}

# What grown people have, as shares of each other: least, most, and what most have. Widths and heights: NIOSH's survey of 3997 workers of all the peoples of the United States (Zhuang and Bradtmiller 2005; the
# report's table 8: men and women, cheekbones 143.5 +- 6.9 and 135.1 +- 6.5 mm wide, jaw 120.4 +- 10.4 and 110.1 +- 8.9, nose root to chin 122.7 +- 7.0 and 113.4 +- 6.1, to the nose's base 52.0 +- 4.1 and
# 48.2 +- 3.8, nose 21.1 +- 2.7 and 19.8 +- 2.7 out, mouth 51.1 +- 4.2 and 48.0 +- 4.0, pupils 64.5 +- 3.6 and 61.9 +- 3.5, head 197.3 +- 7.4 and 187.5 +- 7.2 long): some 2.7 spreads to either side, more where
# the world has more. Depths: Arnett's profiles (1999: cheekbone 21 to 25 +- 2 to 4 behind the nose's base, under the pupil 15 to 18 +- 2) as they are quoted, held against two mean faces that were read,
# MediaPipe's canonical one and OpenFace's: corners of the mouth .35 and .37 of its width behind the upper lip. An eyeball is 24 mm across in everybody, its front
# 10 to 23 mm before the bone at the outer corner (Hertel's measure), and the skin a little further out lies some 5 mm deeper.
_FACE = {"height": (.72, 1.06, .85), "jaw": (.62, 1.03, .8), "eyes": (.38, .55, .46), "mouth": (.26, .48, .36), "nose": (.32, .52, .425), "lips": (.52, .685, .61), "tip": (.22, .61, .41), "ball": (.31, .5, .38), "bulge": (.13, .48, .3),
         "cheek": (.07, .23, .13), "corner": (.205, .5, .32), "outer": (.16, .6, .34), "ear": (.4, .62, .5), "skull": (1.25, 2.1, 1.63), "crown": (1.55, 2.3, 1.9), "neck": (.6, 1.25, .8)}


def _unit(x):
    return x / max(float(np.linalg.norm(x)), 1e-30)


class _Looks:
    """How far a mesh reaches along one axis, where it is met by a straight line along it."""
    def __init__(self, t):
        self.t, self.lo, self.hi = t, t.min(1), t.max(1)

    def __call__(self, a, p, b, q):
        c = 3 - a - b
        t = self.t[np.flatnonzero((self.lo[:, a] <= p) & (self.hi[:, a] >= p) & (self.lo[:, b] <= q) & (self.hi[:, b] >= q))]
        x, y = t[:, :, a] - p, t[:, :, b] - q
        w = np.stack([x[:, (i + 1) % 3] * y[:, (i + 2) % 3] - x[:, (i + 2) % 3] * y[:, (i + 1) % 3] for i in range(3)], 1)
        s = w.sum(1)
        on = ((w >= 0).all(1) | (w <= 0).all(1)) & (abs(s) > 1e-14)
        return (w[on] * t[on][:, :, c]).sum(1) / s[on]

    def front(self, x, y):
        h = self(0, x, 1, y)
        return float(h.max()) if len(h) else np.nan

    def half(self, y, z, most):
        """Half the width at a height and a depth."""
        h = abs(self(1, y, 2, z))
        h = h[h < most]
        return float(h.max()) if len(h) else np.nan


def _profile(look, eye, u, x):
    """Root, tip and base of a nose, the front of the chin and its underside, on the line down the middle of a face: (height, depth) each; None where that is no face's line."""
    y = eye + u * np.arange(.7, -2.6, -.02)
    z = np.array([look.front(x + .004 * u, k) for k in y])
    z = np.where(np.isfinite(z), z, -1e30)
    of = lambda a, b: np.flatnonzero((y < a) & (y > b))                 # noqa: E731

    def hollow(a, b):
        """How far the line lies behind the straight one from its a-th place to its b-th."""
        return z[a] + (z[b] - z[a]) * (y[a:b + 1] - y[a]) / (y[b] - y[a]) - z[a:b + 1]

    tip = of(eye - .12 * u, eye - 1.25 * u)
    tip = tip[np.argmax(z[tip])]
    up = of(eye + .35 * u, y[tip])
    if len(up) < 5:
        return None
    over = np.argmin(abs(y - eye - .6 * u))
    off = hollow(over, tip)
    up = up[y[up] > y[tip] + .15 * u]
    if not len(up):
        return None
    root = up[np.argmin(z[up])]
    if z[root] > z[over:root + 1].max() - .025 * u or root == up[0]:    # no hollow: the bend where a brow runs straight into the nose
        root = up[np.argmax(off[up - over])]
    lip = of(y[tip] - .25 * u, y[tip] - .75 * u)
    lip = lip[np.argmax(z[lip])]
    base = tip + np.argmax(hollow(tip, lip))
    for fall in (.35, .2):                                              # the shallower one for a face laid flat
        low = most = lip
        while low < len(y) - 1 and z[low + 1] >= z[most] - fall * u:
            low += 1
            most = low if z[low] > z[most] else most
        if low < len(y) - 1:
            break
    else:
        return None                                                     # no underside: a neck as far out as the chin
    chin = of(y[low] + .5 * u, y[low] - 1e-9)
    chin = chin[np.argmax(z[chin])] if len(chin) else low
    if z[tip] - max(z[root], z[base]) < .04 * u or not y[root] > y[tip] > y[base] > y[chin] or (z[[root, tip, base, chin]] < -1e29).any():
        return None
    return {k: np.array([y[i], z[i]]) for k, i in (("root", root), ("tip", tip), ("base", base), ("chin", chin), ("low", low))}


def _seam(look, u, most):
    """Where the side of a face, from beside the eye to before the ear, is bent inward the tightest: 1 / its radius, and the place; as the eye sees it, over a quarter of the way between the pupils."""
    d = .04 * u
    y, z = np.arange(.75 * u, -1.35 * u, -d), np.arange(-.18 * u, -.86 * u, -d)
    near = _Looks(look.t[(look.lo[:, 2] < z[0]) & (look.hi[:, 2] > z[-1]) & (look.lo[:, 1] < y[0]) & (look.hi[:, 1] > y[-1])])
    h = np.array([[near.half(a, b, most) for b in z] for a in y])
    a, b = (x.reshape(-1) * d for x in np.meshgrid(np.arange(-3, 4), np.arange(-3, 4), indexing="ij"))
    fit = np.linalg.pinv(np.stack([np.ones(49), a, b, a * a / 2, a * b, b * b / 2], 1))
    w = np.lib.stride_tricks.sliding_window_view(h, (7, 7))
    # An ear, a strap or an edge of the mesh is no bend of the skin.
    good = np.isfinite(w).all((2, 3)) & (np.abs(np.diff(w, axis=2)).max((2, 3)) < 2 * d) & (np.abs(np.diff(w, axis=3)).max((2, 3)) < 2 * d)
    if not good.any():
        return 0., None
    c = w[good].reshape(-1, 49) @ fit.T
    p, q, long = c[:, 1], c[:, 2], np.sqrt(1 + c[:, 1] ** 2 + c[:, 2] ** 2)
    middle = ((1 + q * q) * c[:, 3] - 2 * p * q * c[:, 4] + (1 + p * p) * c[:, 5]) / (2 * long ** 3)
    bent = middle + np.sqrt(np.maximum(middle ** 2 - (c[:, 3] * c[:, 5] - c[:, 4] ** 2) / long ** 4, 0))
    i = int(bent.argmax())
    j, k = np.argwhere(good)[i] + 3
    return float(bent[i]), np.array([h[j, k], y[j], z[k]])


class _Within(list):
    """What face() has to say; what it measured is in .measured, what it could not in .not_measured."""
    def __repr__(self):
        said = ", ".join(f"{k} {x:.4g} ({lo:.4g} to {hi:.4g})" for k, (x, lo, hi, _) in self.measured.items())
        rest = f"; not measured: {', '.join(self.not_measured)}" if self.not_measured else ""
        return (f"{list(self)}, of {len(self.measured)} measured: " if self else f"[]: all {len(self.measured)} measured lie as people have them{self.unit}: " if self.measured else "[]: nothing of it could be measured") + said + rest


def face(places, mesh=None, ball=None, scale=None, drawn=False):
    """What no grown human face has, of places you give: {"eye_l": (x, y, z) the ball's middle, "inner_l" and "outer_l" its corners, "root" "tip" "base" of the nose, "mouth_l" a corner, "lip" its middle,
    "chin", "jaw_l", "cheek_l" "cheek_r", "ear_l" its front edge at the hole, "crown", "back", .. "_r"}, only those you have, in any unit; on the middle line no side. mesh: the head's own skin, without hair: with the eyes alone,
    the rest is found and measured on it. ball: an eyeball's radius. A line for each, the worst first, with what to move; printed, and handed back as a list, empty when all is within: shown, it says then what
    was measured, and .measured has it: {"eyes": (yours, least, most, usual)}. Wide ranges: old, stout,
    of any people. What you mean otherwise: scale={"eyes": 1.3} times a human's. drawn=True, a stylised face: twice as wide, and the worst line alone."""
    if not isinstance(places, dict) or not places:
        raise Wrong("face takes a dict of places", '{"eye_l": (x, y, z), "eye_r": .., "tip": .., "mouth_l": .., "chin": ..}')
    P, odd, h, scale = {}, [], {k: np.array(x) for k, x in _FACE.items()}, dict(scale or {})
    for k, x in scale.items():
        if k not in h:
            raise Wrong(f"face: scale has no {k}", "one of " + ", ".join(h))
        h[k] = h[k] * float(x)
    for key, x in places.items():
        try:
            p = np.asarray(x, np.float64)
        except (TypeError, ValueError):
            p = np.empty(0)
        if p.shape != (3,) or not np.isfinite(p).all():
            raise Wrong(f"face: {key} is one place (x, y, z)")
        words = [w.lower() for w in re.findall(r"[A-Z]?[a-z]+|[A-Z]+(?![a-z])", key if isinstance(key, str) else "_".join(map(str, key)) if isinstance(key, tuple) else str(key))]
        side = "".join({"l": "l", "left": "l", "r": "r", "right": "r"}.get(w, "") for w in words)
        name = _SPOTS.get("".join(w for w in words if w not in ("l", "left", "r", "right")))
        name = "lip" if name == "mouth" and not side else name
        if name is None or len(side) > 1:
            odd.append(key)
        else:
            P[name, side] = p
    if not P:
        raise Wrong(f"face knows none of the places {', '.join(map(str, odd[:6]))}", "names like eye_l inner_l outer_l root tip base mouth_l lip chin jaw_l cheek_l ear_l crown back")
    # ---- the face's own ways: to its left, up, to its front
    if ball is not None and not (np.ndim(ball) == 0 and 0 < float(ball) < np.inf):
        raise Wrong("face: ball is an eyeball's radius, over 0")
    two = [k for k, s in P if s == "l" and (k, "r") in P]
    same = [k for k in two if np.linalg.norm(P[k, "l"] - P[k, "r"]) < 1e-9]
    if same:
        raise Wrong(f"face: {same[0]}_l and {same[0]}_r are one place")
    mid = {k: (P[k, "l"] + P[k, "r"]) / 2 for k in two} | {k: p for (k, s), p in P.items() if not s}
    one = {k: P[k, s] for k, s in P if s and k not in two}
    if not two:
        if mesh is None or not one:
            raise Wrong("face wants both sides of one thing at least", '"eye_l" and "eye_r", or "mouth_l" and "mouth_r"')
        left, x0 = np.array([1., 0, 0]), float(np.mean([p[0] for p in mid.values()])) if mid else 0.
        mid |= {k: np.array([x0, *p[1:]]) for k, p in one.items()}
    else:
        left = _unit(sum(_unit(P[k, "l"] - P[k, "r"]) for k in two))
        x0 = float(np.mean([mid[k] @ left for k in two]))
        mid |= {k: p - left * (p @ left - x0) for k, p in one.items()}
    wide = {k: abs(float((P[k, "l"] - P[k, "r"]) @ left)) for k in two} | {k: 2 * abs(float(p @ left) - x0) for k, p in one.items()}
    top = next((mid[k] for k in ("root", "eye", "inner", "outer") if k in mid), None)
    low = next((mid[k] for k in ("chin", "lip", "mouth", "base") if k in mid), None)
    up = top - low if top is not None and low is not None else np.array([0, 0, 1.]) if mesh is not None else None
    if up is None:
        raise Wrong("face wants something above and something below", '"eye_l", "eye_r" and "chin", or a mesh')
    up = _unit(up - left * (up @ left))
    found, look, u, eye = None, None, wide.get("eye"), mid.get("eye")
    if mesh is not None and u and eye is not None:
        t = _f64(mesh.v)[mesh.f]
        t = t[(abs(t - eye) < 4.5 * u).all((1, 2))]
        for _ in range(3):                                              # upright is from the chin's front to the nose's root
            axes = np.stack([left, up, np.cross(left, up)])
            look = _Looks((t - eye) @ axes.T) if len(t) else None
            found = _profile(look, 0., u, 0.) if look else None
            if found is None:
                break
            lean = float(np.arctan2(*(found["root"] - found["chin"])[::-1]))
            if abs(lean) < .01 or abs(lean) > .7:
                break
            up = _unit(axes[1] * np.cos(lean) + axes[2] * np.sin(lean))
        if found is None:
            look = None
    axes = np.stack([left, up, np.cross(left, up)])
    o = next(p for p in (eye, top, *mid.values()) if p is not None)
    at = {k: ((p - o) @ axes.T)[1:] for k, p in mid.items()}            # (height, depth)
    if found:                                                           # what is on the mesh lies where the mesh is
        for k in ("root", "tip", "base"):
            if k in at:
                z = look.front(.004 * u, at[k][0])
                at[k] = np.array([at[k][0], z]) if np.isfinite(z) else found[k]
        at = found | at
        at["chin"] = found["chin"]
    at.setdefault("low", at.get("chin"))
    # ---- in millimetres where the size tells the unit
    size = wide.get("eye") or wide.get("outer") or wide.get("mouth") or wide.get("cheek") or 0
    unit = 1000 if .03 < size < .2 else 10 if 3 < size < 20 else 1 if 30 < size < 200 else None
    said = lambda x, of=" mm": f"{x * unit:.{0 if x * unit >= 10 else 1}f}{of}" if unit else f"{x:.3g}"        # noqa: E731
    lines = [(9., f"{', '.join(map(str, odd[:6]))}: no name of a place it knows, and not looked at. Fix: eye inner outer mouth jaw cheek ear with _l or _r, root tip base lip chin crown back")] if odd else []

    measured = {}

    def out(of, x, by, what, small, large):
        """x against its range, a share of `by`."""
        if x is None or by is None or not np.isfinite(x) or not np.isfinite(by) or by <= 0:
            return
        lo, hi, most = h[of]
        if drawn:
            lo, hi = most - 2 * (most - lo), most + 2 * (hi - most)
        k = unit or 1
        measured.setdefault(of, (x * k, max(lo, 0) * by * k, hi * by * k, most * by * k))
        if lo * by <= x <= hi * by or (small if x < lo * by else large) is None:
            return
        how = (lo * by - x if x < lo * by else x - hi * by) / ((hi - lo) * by)
        lines.append((how, f"{what} {said(x)}, and in people {said(max(lo, 0) * by, '')} to {said(hi * by)}, mostly {said(most * by, '')}. Fix: {(small if x < lo * by else large).format(said(abs(most * by - x)))}"))

    high = lambda a, b: float(at[a][0] - at[b][0]) if at.get(a) is not None and at.get(b) is not None else None        # noqa: E731
    deep = lambda a, b: float(at[a][1] - at[b][1]) if at.get(a) is not None and at.get(b) is not None else None        # noqa: E731
    cheeks, tall = wide.get("cheek"), high("root", "low")
    mouth = at.get("lip", at.get("mouth"))
    if look:
        if cheeks is None:                                              # the widest before the ears, which stand out at once
            for y in np.linspace(0, at["base"][0], 9):
                last, more = None, .3 * u
                for z in np.arange(-.15, -.95, -.05) * u:
                    w = look.half(y, z, 2.2 * u)
                    if not np.isfinite(w) or last and w > last + more + .025 * u:
                        break
                    last, more = w, min(more, max(w - last, 0)) if last else more
                cheeks = max(cheeks or 0, 2 * (last or 0)) or None
    out("height", tall, cheeks, "the face, from the nose's root to the chin, is", "squeezed flat: {} longer from eyes to chin, or narrower across the cheeks", "{} shorter, or wider across the cheeks")
    if cheeks is None and tall and "eyes" in h:        # no cheeks said and none to measure: by how tall the face is, more loosely
        h["eyes"] = h["eyes"] * [.87, 1.13, 1] / _FACE["height"][2]
    out("eyes", wide.get("eye"), tall if cheeks is None else cheeks, "from pupil to pupil it is", "eyes {} further apart" + ", or narrower cheeks" * bool(cheeks), "eyes {} nearer together, or " + ("wider cheeks" if cheeks else "a longer face"))
    out("mouth", wide.get("mouth"), cheeks, "the mouth's width is", "{} wider", "{} narrower")
    out("nose", high("root", "base"), tall, "the nose, root to base, is", "its base {} lower", "its base {} higher, and what is below longer")
    if mouth is not None and at.get("root") is not None and not any(" the nose, root to base" in " " + x for _, x in lines):
        out("lips", float(at["root"][0] - mouth[0]), tall, "the mouth lies below the nose's root by", "{} lower", "the mouth {} higher, or the chin lower")
    out("tip", deep("tip", "base"), high("root", "base"), "the nose's tip stands before its base by", "{} further out", "{} further in")
    # Eyeballs are as large in all people, within a millimetre: of one that size it is the eyes that stand wrong.
    size = 2 * ball * unit if ball and unit else 0
    lo, hi, most = (22 <= size <= 27) * h["ball"]
    if lo * u > 2 * ball or hi * u < 2 * ball if most and u else False:
        measured["ball"] = (size, lo * u * unit, hi * u * unit, most * u * unit)
        lines = [x for x in lines if " from pupil to pupil" not in " " + x[1]] + [(abs(size / (u * unit) - most) / (hi - lo) + 1, f"from pupil to pupil it is {said(u)}, and in people whose eyeballs are {said(2 * ball)} wide, as these are and as all have them, "
                                                                                   f"{24 / hi:.0f} to {24 / lo:.0f} mm, mostly {24 / most:.0f}. Fix: eyes {said(abs(u - 24 / most / unit))} {'nearer together' if u * unit > 63 else 'further apart'}, and the balls as they are")]
    out("ball", 2 * ball if ball and "ball" not in measured else None, wide.get("eye"), "an eyeball's width is", "{} larger", "{} smaller, opening and lids with it: round so large a ball they lie flat")
    out("outer", deep("root", "outer"), wide.get("eye"), "the outer corners of the eyes lie behind the nose's root by", "{} further back: the eyes turn round the face", "{} further forward")
    ear = at.get("ear")
    if look:
        jaw = [look.half(at["base"][0] - .36 * high("base", "low"), z * u, 2.2 * u) for z in np.arange(-.05, -.85, -.1)] if ear is None or ear[1] < -.9 * u else []
        jaw = 2 * float(np.nanmax(jaw)) if np.isfinite(jaw).any() else None
        out("jaw", wide.get("jaw", jaw), cheeks, "the jaw's width, at the mouth's height, is", "{} wider", "{} narrower")
        if cheeks:
            y = at["base"][0] / 2
            z = [look.front(k * .28 * cheeks, y) for k in (-1, 1)]
            out("cheek", float(at["base"][1] - np.mean(z)), cheeks, f"the cheeks, {said(.28 * cheeks)} to the side and half way down the nose, lie behind the nose's base by", "a flat mask: {} further back there, more to the sides", "{} further forward")
        if ball:
            z = [look.front(s * .92 * u, 0) for s in (-1, 1)]
            out("bulge", float(at["eye"][1] + ball - np.mean(z)), u, f"the fronts of the eyeballs stand before the skin {said(.42 * u)} outward of the pupils by", "{} further out, or what is beside them further back", "{} further in, or what is beside them further out")
        if mouth is not None and wide.get("mouth"):
            y, x = float(at["mouth"][0]) if "mouth" in at else mouth[0], wide["mouth"] / 2
            lip = max(look.front(.004 * u, mouth[0] + k * u) for k in np.arange(0, .2, .02))
            z = [look.front(s * k * x, y) for s in (-1, 1) for k in (1., 1.08)]
            out("corner", float(lip - np.mean(z)), 2 * x, "the corners of the mouth lie behind the upper lip by", "{} further back: lips go round the teeth as round a cylinder, cheeks with them", "{} further forward")
        # A cheek under its bone is hollow as a dish is, not as a gap between two balls: eight ready people of 20 to 75, lean ones too, have 1.3 at the most, heads of melted balls 3 to 9.
        bent, spot = _seam(look, u, 1.25 * u)
        if bent * u > 2.2 and not drawn:
            lines.append((bent * u / 2.2 - 1, f"the side of the face has a seam at {(o + spot @ axes).round(4).tolist()}: the skin turns inward there round {said(1 / bent)}, and in heads without one round {said(u / 2.2)} or more. Fix: balls and bones "
                          "that lie beside each other show as such: one skin over them, ra.through(lines, rough form), or melted three times as wide"))
        p = look.t.reshape(-1, 3)
        neck = [[look.half(y, z * u, 2.2 * u) for z in np.arange(-.6, -2.3, -.15)] for y in at["low"][0] - np.array([.4, .55, .7]) * u]
        neck = [2 * np.nanmax(x) if np.isfinite(x).any() else np.nan for x in neck]
        if np.isfinite(neck).all() and min(neck) > .3 * u:
            out("neck", float(min(neck)), cheeks, "the neck's width is", "{} wider", None)
        brow = max(look.front(.004 * u, at["root"][0] + k * u) for k in np.arange(0, .8, .05))
        back, crown = float(p[p[:, 1] > 0][:, 2].min()), float(p[:, 1].max())
        # Hair, a hat or a hood on it make it larger, and nothing makes it smaller; one cut off behind is no whole head.
        if at.get("back") is None and brow - back > 1.6 * u:
            out("skull", brow - back, tall, "the head's length, brow to back, is", "the back of the skull {} further back", None)
        if at.get("crown") is None and crown > 1. * u:
            out("crown", crown - float(at["low"][0]), tall, "the head's height, chin to crown, is", "the crown {} higher", None)
        if ear is not None and brow - back > 1.6 * u and at.get("back") is None and (brow - back) < h["skull"][1] * tall:
            out("ear", float(brow - ear[1]), brow - back, "the ear's front lies behind the brow by", "ears {} further back: the face is as deep as the skull behind it", "ears {} further forward")
    else:
        out("jaw", wide.get("jaw"), cheeks, "the jaw's width is", "{} wider", "{} narrower")
        if at.get("cheek") is not None and at.get("lip") is not None and wide.get("mouth"):
            out("corner", deep("lip", "mouth"), wide["mouth"] * 1.0, "the corners of the mouth lie behind the lips by", None, "{} further forward")
    out("skull", deep("root", "back"), tall, "the head's length, from the nose's root to its back, is", "the back of the skull {} further back", "{} shorter behind")
    out("crown", high("crown", "low"), tall, "the head's height, chin to crown, is", "the crown {} higher", "the crown {} lower")
    if at.get("back") is not None:
        out("ear", deep("root", "ear"), deep("root", "back"), "the ear's front lies behind the nose's root by", "ears {} further back: the face is as deep as the skull behind it", "ears {} further forward")
    lines = [x for _, x in sorted(lines, key=lambda x: -x[0])][:1 if drawn else None]
    if lines:
        _shown({"wrong": ["face: " + x for x in lines]})
    lines = _Within(lines)
    lines.measured, lines.not_measured = measured, [k for k in _FACE if k not in measured]
    lines.unit = ", mm" if unit else ""
    return lines


def _one(x):
    return x / max(np.linalg.norm(x), 1e-30)


def _quat(degrees):
    """Turned about x, then y, then z, as x y z w."""
    a = np.radians(np.asarray(degrees, np.float64)) / 2
    (cx, cy, cz), (sx, sy, sz) = np.moveaxis(np.cos(a), -1, 0), np.moveaxis(np.sin(a), -1, 0)
    return np.stack([sx * cy * cz - cx * sy * sz, cx * sy * cz + sx * cy * sz, cx * cy * sz - sx * sy * cz, cx * cy * cz + sx * sy * sz], -1).astype(np.float32)


def _matrix(q, at):
    x, y, z, w = (float(k) for k in q)
    m = np.eye(4)
    m[:3, :3] = [[1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)], [2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)], [2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)]]
    m[:3, 3] = at
    return m


def _turn(m):
    """A turn as 3 by 3, as x y z w."""
    k = np.array([[m[0, 0] - m[1, 1] - m[2, 2], 0, 0, 0], [m[0, 1] + m[1, 0], m[1, 1] - m[0, 0] - m[2, 2], 0, 0],
                  [m[0, 2] + m[2, 0], m[1, 2] + m[2, 1], m[2, 2] - m[0, 0] - m[1, 1], 0], [m[2, 1] - m[1, 2], m[0, 2] - m[2, 0], m[1, 0] - m[0, 1], m[0, 0] + m[1, 1] + m[2, 2]]])
    q = np.linalg.eigh(k)[1][:, -1]
    return q if q[3] >= 0 else -q


def _bytes(x, name, vector=False):
    x = np.asarray(x)
    if x.dtype != np.uint8:
        if x.dtype.kind != "f":
            raise Wrong(f"{name} is of {x.dtype}: pictures are uint8, or floats 0 to 1")
        if not np.isfinite(x).all():
            at = _first(~np.isfinite(x))
            raise Wrong(f"{name}[{', '.join(map(str, at))}] is {x[at]}")
        if x.size and x.max() > 1.5:
            raise Wrong(f"{name} goes up to {x.max():.4g}: floats are 0 to 1", "divide it, or make it uint8")
        # Directions come as they are, -1 to 1, or as a picture has them, 0 to 1: the one of the two that is one long.
        if vector and x.size and x.ndim == 3 and x.shape[2] >= 3 and x.min() >= 0:
            some = np.float32(x[::max(1, len(x) // 256), ::max(1, x.shape[1] // 256), :3])
            off = lambda v: np.median(np.abs(np.linalg.norm(v, axis=-1) - 1))
            vector = off(some) <= off(some * 2 - 1)
        x = np.clip((x * .5 + .5 if vector else x) * 255 + .5, 0, 255).astype(np.uint8)
    return x


def _plane(name, k, x, high=None):
    """One number a pixel, 0 to 1."""
    x = _bytes(x, f"{name}'s {k}")
    x = (x if x.ndim == 2 else x[..., 0]) / np.float32(255)
    if high is not None and x.shape != high:
        raise Wrong(f"{name}: {k} is {x.shape[:2]} and lies over one of {high}: they are to be alike")
    return x


def _seen_through(name, said):
    """What is painted of how far it is seen through, as glTF has it: dirt on glass into its colour and its clearness, sheer= as a picture into the alpha of its colour. Whether it fades by that."""
    line = lambda x: np.where(x <= .04045, x / 12.92, ((x + .055) / 1.055) ** 2.4)
    flat = lambda k, x: np.float32((_hue(f"{name}'s {k}", x).reshape(-1)[:3] / 255.) if _hue(f"{name}'s {k}", x).dtype == np.uint8 else _hue(f"{name}'s {k}", x).reshape(-1)[:3])
    if "dirt" in said:
        dirt = said.pop("dirt")
        if np.ndim(said.get("glass")) < 2:
            raise Wrong(f"{name}: dirt lies where its glass is not clear, and glass is {said.get('glass')!r}", '"glass": a picture, 1 bare and 0 covered, with "dirt": its colours')
        if np.ndim(said.get("color")) >= 2:
            raise Wrong(f"{name}: with dirt its color is that of the glass alone, one colour", 'the colours of the dirt in "dirt"')
        bare = _plane(name, "glass", said["glass"])[..., None]
        c = _bytes(dirt, f"{name}'s dirt")[..., :3] / np.float32(255) if np.ndim(dirt) == 3 else np.broadcast_to(flat("dirt", dirt), bare.shape[:2] + (3,))
        if c.shape[:2] != bare.shape[:2]:
            raise Wrong(f"{name}: dirt is {c.shape[:2]} and glass {bare.shape[:2]}: they are to be alike")
        # One colour serves what is thrown back and what goes through: so that of a share a of dirt a x its colour comes back, and of what is behind all that it leaves bare.
        face = (1, 1, 1) if said.get("color") is None or (said.get("depth") or 0) > 0 else line(flat("color", said["color"]))
        both = bare * np.float32(face) + (1 - bare) * line(c)
        through = np.clip(bare[..., 0] * np.mean(face) / np.maximum(both.mean(-1), 1e-4), 0, 1)
        if "color" in said:
            said["inside"] = said["color"]
        said["color"] = np.float32(np.where(both <= .0031308, both * 12.92, 1.055 * np.maximum(both, 1e-7) ** (1 / 2.4) - .055).clip(0, 1))
        said.setdefault("rough", np.float32(.04 + .7 * (1 - bare[..., 0])))
        said["glass"] = np.float32(through)
    if np.ndim(said.get("sheer")) < 2:
        return False
    for k in ("glass", "cut"):
        if said.get(k) is not None:
            raise Wrong(f"{name} has sheer and {k}: seen through by a picture, glass, or holes that are cut, one of them")
    there = 1 - _plane(name, "sheer", said.pop("sheer"))
    c = said.get("color", (0, 0, 0) if "glow" in said else (1, 1, 1))           # light has no body of its own
    c = _bytes(c, f"{name}'s color")[..., :3] if np.ndim(c) == 3 else np.uint8(np.rint(np.broadcast_to(flat("color", c), there.shape + (3,)) * 255))
    if c.shape[:2] != there.shape:
        raise Wrong(f"{name}: color is {c.shape[:2]} and sheer {there.shape}: they are to be alike")
    said["color"] = np.concatenate([c, np.uint8(np.rint(there * 255))[..., None]], -1)
    said.setdefault("two_sided", True)
    if "glow" in said and "like" not in said:
        said.setdefault("rough", 1.)
    return True


def _a_picture(name, k, x):
    """Refuses what is no picture: another order of its sides, or nothing in it."""
    if np.ndim(x) < 2 and not (np.ndim(x) == 1 and len(x) not in (3, 4)) or isinstance(x, str):
        return
    s, deep = np.shape(x), (3, 4) if k in ("color", "normal", "glow", "dirt") else (1, 2, 3, 4)
    if 0 in s:
        raise Wrong(f"{name}: its {k} is {s}, and there is nothing in it")
    if len(s) == 1 or len(s) > 3 or len(s) == 3 and s[2] not in deep or max(s[:2]) > 8192:
        raise Wrong(f"{name}: its {k} is {s}, and a picture is (rows, columns, 3), or (rows, columns), 8192 at most", "np.moveaxis(it, 0, -1)" if len(s) == 3 and s[0] in deep and min(s[1:]) > 4 else None)


def _stuff(name, i, said, pics):
    """The pictures of a material into `pics`, all else of it as the recipe's material() call."""
    for k in ("height", "edge", "cavity", "thin", "proud", "p", "n", "face", "mat", "mask"):
        if np.ndim(said.get(k)) >= 2:
            said.pop(k)         # of bake(), to paint by
    for k in ("color", "under", "glow"):
        if not isinstance(said.get(k), str) and np.shape(said.get(k)) == (3,):
            c = _hue(f"{name}'s {k}", said[k])
            said[k] = "#%02x%02x%02x" % tuple(c) if c.dtype == np.uint8 else tuple(float(x) for x in c)
    said.pop("came", None)
    for k in ("color", "normal", "glow", "rough", "metal", "ao", "glass", "sheer", "dirt"):
        _a_picture(name, k, said.get(k))
    fades = _seen_through(name, said)
    maps = {k: said.pop(k) for k in list(said) if k in ("color", "normal", "glow", "rough", "metal", "ao", "glass") and np.ndim(said[k]) >= 2}
    if (inside := said.pop("inside", None)) is not None and "color" in maps:
        said["color"] = inside
    if "glass" in maps:
        x = _bytes(maps["glass"], f"{name}'s glass")
        pics[f"clear{i}"], said["glass"] = np.repeat((x if x.ndim == 2 else x[..., 0])[..., None], 3, 2), 1
    if maps and said.get("glass") and "like" not in said:
        said.setdefault("rough", .04)           # unsaid, glTF has a rough metal under a picture
    for k in ("color", "normal", "glow"):
        if k in maps:
            x = _bytes(maps[k], f"{name}'s {k}", k == "normal")
            pics[f"{k}{i}"] = np.repeat(x[..., None], 3, 2) if x.ndim == 2 else x
    grey = {k: _bytes(maps[k], f"{name}'s {k}") for k in ("ao", "rough", "metal") if k in maps}
    if grey:
        grey = {k: x[..., 0] if x.ndim == 3 else x for k, x in grey.items()}
        size = {x.shape for x in grey.values()}
        if len(size) > 1:
            raise Wrong(f"{name}: " + ", ".join(f"{k} is {x.shape}" for k, x in grey.items()) + ": they go in one picture, and are to be alike")
        full = lambda k, usual: grey[k] if k in grey else np.full(next(iter(size)), round(255 * float(said.pop(k, usual))), np.uint8)
        pics[f"orm{i}"] = np.stack([full("ao", 1), full("rough", .6), full("metal", 0)], -1)
    elif "like" not in said and ("glass" not in said or "rough" in said):
        # Unsaid, glTF has both 1: a rough metal.
        if maps:
            pics[f"orm{i}"] = np.tile(np.uint8([255, round(255 * float(said.pop("rough", .6))), round(255 * float(said.pop("metal", 0)))]), (8, 8, 1))
        else:
            said.setdefault("rough", .6)
            said.setdefault("metal", 0)
    if "like" not in said and "glass" not in said and "color" not in maps:
        said.setdefault("color", "#ffffff")         # unsaid, material() would take one by its name, over the colours by point
    if maps and "color" not in maps and "color" in said:
        # Glass with a depth has its colour from how far light goes in it: laid on its faces too, a pale one would be a strong green after four of them.
        c = (1, 1, 1) if said.get("glass") and (said.get("depth") or 0) > 0 else said.pop("color")
        c = [int(c.lstrip("#")[j:j + 2], 16) for j in (0, 2, 4)] if isinstance(c, str) else [round(255 * x) for x in c]
        pics[f"color{i}"] = np.tile(np.uint8(c), (8, 8, 1))
    if fades:
        pics.setdefault("fades", []).append(name)
    return "material(%s%s)\n" % (json.dumps(name), "".join(f", {k}={''.join(_words(v))}" for k, v in said.items())) if said else ""


_NUMS = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
_WIDE = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def _pillow(jpeg):
    if isinstance(jpeg, bool) or not isinstance(jpeg, (int, float, np.number)) or not 1 <= jpeg <= 100:
        raise Wrong(f"jpeg={jpeg!r} is how good its pictures stay, 1 to 100", "jpeg=92")
    try:
        from PIL import Image
    except ImportError:
        raise Wrong("jpeg= needs Pillow, and it is not there", "pip install pillow, or leave jpeg= out") from None
    return Image


def _opened(path):
    """What a .glb says and its bytes after that; which pictures of it are colours or roughness and metal, by number, and may be JPEG as far as that goes."""
    with open(path, "rb") as f:
        b = f.read()
    n = struct.unpack_from("<I", b, 12)[0]
    j = json.loads(b[20:20 + n])
    of = lambda t: j["textures"][t["index"]].get("source")
    plain = {of(p[k]) for p in (m.get("pbrMetallicRoughness", {}) for m in j.get("materials", ())) for k in ("baseColorTexture", "metallicRoughnessTexture") if k in p}
    glass = [m for m in j.get("materials", ()) if "KHR_materials_transmission" in m.get("extensions", {})]           # its squares are seen in what is behind it
    plain -= {of(p[k]) for p in (m.get("pbrMetallicRoughness", {}) for m in glass) for k in ("baseColorTexture", "metallicRoughnessTexture") if k in p}
    return j, memoryview(b)[28 + n:], plain - {of(m["normalTexture"]) for m in j.get("materials", ()) if "normalTexture" in m} - {None}


_came = {}          # the JPEGs that read() met, by the pixels in them: their bytes, and whether red was taken out of those pixels
_CAME = 512 << 20   # of bytes, the oldest go


def _pixels(x):
    x = np.ascontiguousarray(x)
    return x.shape, hashlib.sha256(x).digest()


def _keep_came(b, x, rough=False):
    """What came as JPEG goes out as the same bytes, if nobody painted on it: as PNG it is four times as long, and as JPEG again it is worse. Roughness and metal alone are written with white for shade."""
    keep = [(x, False)]
    if rough:
        white = np.array(x)
        white[..., 0] = 255
        keep.append((white, True))
    for y, red in keep:
        _came.setdefault(_pixels(y), (b, red))
    while len(_came) > 1 and sum(len(y) for y in {id(y): y for y, _ in _came.values()}.values()) > _CAME:
        del _came[next(iter(_came))]


def _as_came(path):
    """Those pictures of the .glb that are to the pixel what read() met as JPEG, as that JPEG."""
    j, d, _ = _opened(path)
    new, views, sizes, like = {}, j.get("bufferViews", []), {k[0][:2] for k in _came}, []
    for k, i in enumerate(j.get("images", ())):
        if i.get("mimeType") != "image/png" or "bufferView" not in i:
            continue
        v = views[i["bufferView"]]
        b = d[v.get("byteOffset", 0):v.get("byteOffset", 0) + v["byteLength"]]
        if struct.unpack_from(">II", b, 16)[::-1] in sizes:
            like.append((k, i, b))
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        like = [(k, i, _came.get(x)) for (k, i, _), x in zip(like, pool.map(lambda x: _pixels(_unpacked(x[2])), like))]
    for k, i, was in like:
        if not was:
            continue
        new[i["bufferView"]], i["mimeType"] = was[0], "image/jpeg"
        for m in j.get("materials", ()) if was[1] else ():          # its red is no shade
            if "occlusionTexture" in m and j["textures"][m["occlusionTexture"]["index"]].get("source") == k:
                del m["occlusionTexture"]
    _repacked(path, j, d, new)


def _unpacked(b):
    name = _path(".png")
    try:
        with open(_real(name), "wb") as f:
            f.write(b)
        return picture(name)
    finally:
        _gone([name])


def _as_jpeg(path, good):
    """Those pictures of the .glb as JPEG where they have no holes and that is shorter (by a third, if it is one already: it gets worse each time)."""
    import io
    from PIL import Image
    j, d, plain = _opened(path)
    new, views = {}, j.get("bufferViews", [])
    part = lambda v: d[v.get("byteOffset", 0):v.get("byteOffset", 0) + v["byteLength"]]
    for k in sorted(plain):
        i = j["images"][k]
        if i.get("mimeType") not in ("image/png", "image/jpeg") or "bufferView" not in i:
            continue
        im, o = Image.open(io.BytesIO(part(views[i["bufferView"]]))), io.BytesIO()
        if im.mode != "RGB":
            continue
        im.save(o, "JPEG", quality=good, subsampling=0)
        if o.tell() < views[i["bufferView"]]["byteLength"] * (1 if i["mimeType"] == "image/png" else 2 / 3):
            new[i["bufferView"]], i["mimeType"] = o.getvalue(), "image/jpeg"
    _repacked(path, j, d, new)


def _repacked(path, j, d, new, words=False):
    """The .glb with other bytes for some of its views; all else of it byte for byte, and the file is never half written."""
    if not new and not words:
        return
    out, at, views = [], 0, j["bufferViews"]
    part = lambda v: d[v.get("byteOffset", 0):v.get("byteOffset", 0) + v["byteLength"]]
    for k, v in enumerate(views):
        x = new.get(k, part(v))
        v["byteOffset"], v["byteLength"] = at, len(x)
        out += [x, bytes(-len(x) % 4)]
        at += len(x) + -len(x) % 4
    j["buffers"][0]["byteLength"] = at
    s = json.dumps(j, separators=(",", ":"), ensure_ascii=False).encode()
    s += b" " * (-len(s) % 4)
    with open(path + ".part", "wb") as f:
        f.write(struct.pack("<4sIII4s", b"glTF", 2, 28 + len(s) + at, len(s), b"JSON") + s + struct.pack("<I4s", at, b"BIN\0"))
        f.writelines(out)
    os.replace(path + ".part", path)


def _hulls_off(m):
    """Hulls that came with a mesh and are not its own any more, in words, or None: a piece was taken, or its points went without them."""
    if "unhulled" in vars(m):
        return 'collide: what it was collided with was of the whole, and is not in the file. Fix: collide="convex", or collide=() for none'
    if not m.hulls:
        return None
    lo, hi = np.min([h.v.min(0) for h in m.hulls], 0), np.max([h.v.max(0) for h in m.hulls], 0)
    a, b = (_f64(x) for x in m.bounds())
    size, its = np.linalg.norm(b - a), np.linalg.norm(hi - lo)
    if its > 3 * size or its < size / 30 or (np.maximum(a - hi, lo - b) > .2 * size).any():
        return f'collide: the hulls it came with are {its:.3g} m from end to end about {_at((lo + hi) / 2)}, and it is {size:.3g} m about {_at((a + b) / 2)}. Fix: m.move(scale=) takes them along, or m.hulls = [], and collide="convex"'
    return None


def _shape_odd(name, x, v):
    """A shape that is places and not ways, or goes off as nothing of its size would, in words, or None."""
    x, size = _f64(x), float(np.linalg.norm(np.ptp(v, axis=0)))
    there = np.abs(x - v).max(1) < 1e-6 * size
    if there.mean() > .3 and not there.all() and np.linalg.norm(x[there], axis=1).max() > .05 * size:
        return f"shape {name}: of {there.mean():.0%} of the points it is the place where they stand, so it says places, and is to say how far each goes. Fix: m.shapes[{name!r}] = it - m.v"
    far = float(np.linalg.norm(x, axis=1).max())
    return f"shape {name} goes {far:.3g} m, and all of the mesh is {size:.3g} m long. Fix: metres, and how far each point goes, not where to" if far > 3 * size else None


def _clip_odd(name, c, b):
    """What cannot be meant in a clip, in words, or None: only what no clip that is right would be."""
    t = c.get("turn")
    if t is None or len(t) < 2:
        return None
    t = np.asarray(t)
    if t.shape[-1] == 4:
        if (np.abs(np.abs(t[..., 0]) - 1) < 1e-5).mean() > .5 and not (np.abs(np.abs(t[..., 3]) - 1) < 1e-5).any():
            return f"clip {name}: most of its turns are (1, 0, 0, 0), half a round about x as they are read. Fix: x, y, z, w, so t[..., [1, 2, 3, 0]] of turns that begin with w"
    else:
        most = float(np.abs(t).max())
        near = round(np.degrees(most) / 15) * 15
        if 0 < most < 6.4 and near and abs(most / np.radians(near) - 1) < 2e-6:
            return f"clip {name}: its largest turn is {most:.5g} degrees, which is {near} degrees in radians. Fix: np.degrees(t)"
    if c.get("loop"):
        q = _f64(_quat(t) if t.shape[-1] == 3 else t / np.maximum(np.linalg.norm(t, axis=-1, keepdims=True), 1e-12))
        turned = lambda x, y: np.degrees(2 * np.arccos(np.clip(np.abs((x * y).sum(-1)), 0, 1)))         # noqa: E731
        step, off = turned(q[1:], q[:-1]).max(0), turned(q[-1], q[0])
        off[np.asarray(b.up) < 0] = 0                # the whole may go on, and turn as it goes
        k = int((off - 3 * step).argmax())
        if off[k] > 3 * step.max() + 10:
            return f"clip {name}: loop=True, and from its last frame to its first {b.names[k]} jumps by {off[k]:.0f} degrees, where no step of it is over {step.max():.2g}. Fix: a last frame as the first, or no loop"
    return None


def _large(path, jpeg):
    """A file that GitHub refuses, in words, or None: of one that no repository would take in nobody asks."""
    size = os.path.getsize(_real(path))
    if size <= 100 * 1024 ** 2:
        return None
    try:
        folder, name = os.path.split(os.path.abspath(_real(path)))
        if subprocess.run(["git", "-C", folder, "rev-parse", "--is-inside-work-tree"], capture_output=True, timeout=5).stdout.strip() != b"true" or not subprocess.run(["git", "-C", folder, "check-ignore", "-q", name], capture_output=True, timeout=5).returncode:
            return None
    except (OSError, subprocess.SubprocessError):
        return None
    j, _, plain = _opened(_real(path))
    long = lambda k: j["bufferViews"][j["images"][k]["bufferView"]]["byteLength"]
    all_, some = sum(map(long, range(len(j.get("images", ()))))), sum(long(k) for k in plain if j["images"][k].get("mimeType") == "image/png")
    fix = "write(.., jpeg=92)" if jpeg is None and some > .2 * size else "smaller pictures where nobody comes near" if all_ > .5 * size else "fewer(tris=)"
    return (f"large: {path} has {size / 1e6:.0f} MB, {all_ / 1e6:.0f} of them pictures{f' ({some / 1e6:.0f} colour, roughness and metal as PNG)' if fix.startswith('write') else ''}: "
            f"over 100 MB a file GitHub refuses it. Fix: {fix}")


def _about(p, coats, past):
    """Which of the places p, (.., 3), lie where undercoat() may paint anything of these coats: by cells of 3 cm and more, all that a coat's end is near."""
    o = np.zeros(p.shape[:-1], bool)
    for c in (c.grew for c in coats):
        v, f = c["v"], c["f"]
        ends = np.asarray(c["edge_in"]).reshape(-1)             # 1000 where no end is near
        on = (np.asarray(c["length"]).reshape(-1) > 0) | (ends > -2 * past) & (ends < 1)
        t = v[f[on[f].any(1)]]
        if not len(t):
            continue
        lo, hi = t.min((0, 1)) - .013, t.max((0, 1)) + .013
        cell = max(.03, float((hi - lo).max()) / 200)
        many = ((hi - lo) / cell).astype(int) + 1
        a, b = (((x - lo) / cell).astype(int).clip(0, many - 1) for x in (t.min(1) - .0125, t.max(1) + .0125))
        full = np.zeros(many, bool)
        if (b - a).max() > 24:
            full[:] = True
        else:
            for i in np.ndindex(*((b - a).max(0) + 1)):
                x = a + i
                x = x[(x <= b).all(1)]
                full[x[:, 0], x[:, 1], x[:, 2]] = True
        for i in range(0, len(p), 256):
            x = p[i:i + 256] - np.float32(lo)
            in_ = ((x >= 0) & (x < many * cell)).all(-1)
            x = (x[in_] / np.float32(cell)).astype(np.int32).clip(0, many - 1)
            o[i:i + 256][in_] |= full[x[:, 0], x[:, 1], x[:, 2]]
    return o


def _mean_round(x, r, axis):
    """The mean of each and the r on both sides of it along an axis."""
    o, n = np.empty(x.shape, np.float32), x.shape[axis]
    for i in range(0, x.shape[1 - axis], 512):
        at = (slice(None),) * (1 - axis) + (slice(i, i + 512),)
        s = np.cumsum(np.pad(x[at], [(r + 1, r) if k == axis else (0, 0) for k in range(2)]), axis, dtype=float)
        o[at] = (np.take(s, np.arange(2 * r + 1, n + 2 * r + 1), axis) - np.take(s, np.arange(n), axis)) / (2 * r + 1)
    return o


def _hue(who, x):
    """Colours as they were given, as uint8 or floats 0 to 1: "#8a6b4f", uint8, floats 0 to 1, or any numbers 0 to 255 where they cannot be of 0 to 1."""
    if isinstance(x, str):
        h = x.strip().lstrip("#")
        if len(h) != 6 or set(h.lower()) - set("0123456789abcdef"):
            raise Wrong(f"{who} is {x!r}, and a colour is \"#8a6b4f\", three numbers 0 to 1, or three 0 to 255")
        return np.array([int(h[i:i + 2], 16) for i in (0, 2, 4)], np.uint8)
    x = np.asarray(x)
    if x.dtype == np.uint8 or not x.size:
        return x
    if x.dtype.kind not in "iufb" or not np.isfinite(x).all():
        raise Wrong(f"{who} is of {x.dtype}" if x.dtype.kind not in "iufb" else f"{who}[{', '.join(map(str, _first(~np.isfinite(x))))}] is no number")
    top, low = float(x.max()), float(x.min())
    if low >= -.5 and top <= (1 if x.dtype.kind in "iub" else 1.5):
        return x if x.dtype.kind == "f" and top <= 1 and low >= 0 else np.clip(x.astype(x.dtype if x.dtype.kind == "f" else np.float64), 0, 1)
    # One place over 1 among many that are not is a slip in what was worked out; of whole numbers, and of what goes far, 255 is meant.
    if low < -.5 or top > 255.5 or x.dtype.kind == "f" and (top < 8 or np.median(x.reshape(-1, x.shape[-1]).max(-1)) <= 1.5):
        raise Wrong(f"{who} goes from {low:.4g} to {top:.4g}, and colours are 0 to 1, or 0 to 255", "np.clip(it, 0, 1), or it / 255")
    return np.rint(np.clip(x, 0, 255)).astype(np.uint8)


def _screen(c):
    """Colours as a screen has them, 0..255, of the light a file has."""
    c = np.clip(c, 0, 1)
    return np.rint(255 * np.where(c < .0031308, 12.92 * c, 1.055 * c ** (1 / 2.4) - .055)).astype(np.uint8)


SLOPE, SPREAD = 14, .05


def _hangs_free(m, far):
    """Its weights evened along the cloth, over twice as far as each point is off the skin beyond 12 mm: by the nearest skin alone two neighbours of a skirt go with a leg each.
    And where one point goes with the arm and the next with the ribs, as in an armpit: bones that stand far apart for how near the two points are."""
    x, to = np.unique(np.round(_f64(m.v), 6) + 0., axis=0, return_inverse=True)
    to = to.reshape(-1)
    bones = np.unique(m.joints)
    j = np.searchsorted(bones, m.joints)
    n = len(x)
    w0 = np.zeros((n, len(bones)), np.float32)
    w0[to] = _dense(j.reshape(np.shape(m.joints)), m.weights, len(bones))
    wide = np.zeros(n)
    wide[to] = 2 * np.clip(far - .012, 0, .12)
    e = np.concatenate([to[m.f[:, :2]], to[m.f[:, 1:]], to[m.f[:, ::2]]])
    e = np.unique(np.concatenate([e, e[:, ::-1]]), axis=0)
    e = e[(e[:, 0] != e[:, 1])]
    torn, stands = np.zeros(n, bool), w0 @ np.asarray(m.bones.at, np.float32)[bones]
    torn[e[np.linalg.norm(stands[e[:, 0]] - stands[e[:, 1]], axis=1) > SLOPE * np.maximum(np.linalg.norm(x[e[:, 0]] - x[e[:, 1]], axis=1), .003)]] = True
    if torn.any():
        # Less and less with the way along the cloth: where it ended at once, the jump would only move there.
        way, long = np.where(torn, 0, np.inf), np.linalg.norm(x[e[:, 0]] - x[e[:, 1]], axis=1)
        for _ in range(60):
            was = way.copy()
            np.minimum.at(way, e[:, 1], np.where(way[e[:, 0]] + long < 2 * SPREAD, way[e[:, 0]] + long, np.inf))
            if (was == way).all():
                break
        wide = np.maximum(wide, SPREAD * np.clip(1 - way / (2 * SPREAD), 0, 1))
    k = (.33 * (wide[e[:, 0]] ** 2 + wide[e[:, 1]] ** 2) / np.maximum(((x[e[:, 0]] - x[e[:, 1]]) ** 2).sum(1), 9e-6)).astype(np.float32)
    some = k > 1e-3
    e, k = e[some], k[some]
    if not len(e):
        return
    from_ = np.flatnonzero(np.r_[True, np.diff(e[:, 0]) > 0])
    row = e[from_, 0]
    own = np.ones(n, np.float32)
    own[row] += np.add.reduceat(k, from_)

    def pulled(w):
        o = own[:, None] * w
        o[row] -= np.add.reduceat(w[e[:, 1]] * k[:, None], from_, axis=0)
        return o
    # Each bone's share by itself, all at once: conjugate gradients.
    w = w0.copy()
    r = w0 - pulled(w)
    z = r / own[:, None]
    p, rz = z.copy(), (r * z).sum(0)
    for _ in range(200):
        a = pulled(p)
        by = rz / np.maximum((p * a).sum(0), 1e-30)
        w += by * p
        r -= by * a
        if np.abs(r).max() < .01:
            break
        z = r / own[:, None]
        was, rz = rz, (r * z).sum(0)
        p = z + rz / np.maximum(was, 1e-30) * p
    # Four bones a point are all a game's reader takes. Less the fifth's share none of them jumps where the fourth and the fifth change places.
    j = np.argsort(-w, 1)[:, :5]
    w = np.maximum(np.take_along_axis(w, j, 1), 0)
    j, w = (np.pad(q, ((0, 0), (0, 5 - q.shape[1])))[:, :5] for q in (j, w))
    j, w = j[:, :4], w[:, :4] - np.where(w[:, :1] - w[:, 4:] > 1e-3, w[:, 4:], 0)
    m.joints, m.weights = bones[j][to], (w / np.maximum(w.sum(1, keepdims=True), 1e-9))[to].astype(np.float32)


def _at_time(clip, time):
    """A clip's one pose after so many seconds, as a clip of one frame: between two of its own, what lies between them."""
    if not isinstance(time, (int, float, np.number)) or not np.isfinite(time) or time < 0:
        raise Wrong(f"posed: time is {time!r}, and it is seconds from the clip's beginning")
    clip = clip if isinstance(clip, dict) else {"turn": clip}
    at, o = float(time) * clip.get("fps", 30), {}
    for k, x in (*((k, clip.get(k)) for k in ("turn", "move")), *clip.get("shapes", {}).items()):
        if x is None:
            continue
        x = np.asarray(x)
        i = min(int(at + 1e-4), len(x) - 1)
        a, b = x[i:i + 1], x[min(i + 1, len(x) - 1)][None]
        s = np.clip(at - i, 0, 1)
        if s > 1e-4 and i + 1 < len(x):
            if k == "turn":
                a, b = (_f64(_quat(y) if y.shape[-1] == 3 else y / np.maximum(np.linalg.norm(y, axis=-1, keepdims=True), 1e-12)) for y in (a, b))
                b = np.where((a * b).sum(-1, keepdims=True) < 0, -b, b)
            a = a * (1 - s) + b * s
        o.setdefault("shapes", {})[k] = a
        if k in ("turn", "move"):
            o[k] = o["shapes"].pop(k)
    return o


def _stances(b, clip, frames):
    """How each bone has moved from where it rests, (frames, bones, 3, 4), at those frames of a clip as write() takes it."""
    rest = np.stack([_matrix(q, p) for q, p in zip(b.turn, b.at)])
    back = np.linalg.inv(rest)
    t = np.zeros((len(frames), len(b), 3)) if clip.get("turn") is None else np.asarray(clip["turn"])[frames]
    x, y, z, w = np.moveaxis(_f64(_quat(t) if t.shape[-1] == 3 else t / np.maximum(np.linalg.norm(t, axis=-1, keepdims=True), 1e-12)), -1, 0)
    turn = np.zeros(x.shape + (4, 4))
    turn[..., :3, :3] = np.moveaxis(np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y)], [2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x)],
                                              [2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y)]]), (0, 1), (-2, -1))
    turn[..., 3, 3] = 1
    o = np.empty_like(turn)
    for i in range(len(b)):
        up = b.up[i]
        local = np.tile(back[up] @ rest[i] if up >= 0 else rest[i], (len(frames), 1, 1))
        if clip.get("move") is not None:
            local[:, :3, 3] += np.asarray(clip["move"])[frames, i]
        local = local @ turn[:, i]
        o[:, i] = o[:, up] @ local if up >= 0 else local
    return (o @ back)[:, :, :3].astype(np.float32)


def _ways_at(x, f):
    n, o = np.cross(x[f[:, 1]] - x[f[:, 0]], x[f[:, 2]] - x[f[:, 0]]), np.zeros_like(x)
    for k in range(3):
        for j in range(3):
            o[:, j] += np.bincount(f[:, k], n[:, j], len(x))
    return o / np.maximum(np.linalg.norm(o, axis=1, keepdims=True), 1e-30)


def _springs(x, f):
    """The edges of a mesh, how strongly each holds its two points together (by the angles opposite), and how much skin is each point's."""
    size, n = np.linalg.norm(np.cross(x[f[:, 1]] - x[f[:, 0]], x[f[:, 2]] - x[f[:, 0]]), axis=1), len(x)
    all_ = []
    for i in range(3):
        a, b, c = f[:, i], f[:, (i + 1) % 3], f[:, (i + 2) % 3]
        all_.append((np.minimum(a, b) * n + np.maximum(a, b), ((x[a] - x[c]) * (x[b] - x[c])).sum(1) / np.maximum(size, 1e-30) / 2))
    e, at = np.unique(np.concatenate([y[0] for y in all_]), return_inverse=True)
    w = np.bincount(at.reshape(-1), np.concatenate([y[1] for y in all_]), len(e))
    return np.stack([e // n, e % n], 1), np.clip(w, .02, 20), np.bincount(f.reshape(-1), np.repeat(size / 6, 3), n)


def _eased(e, w, own, says, x, most=2000):
    """x of (springs + own) x = says, a column each: by conjugate gradients."""
    n = len(own)
    (a, b), says = e.T, says.reshape(n, -1)
    x = x.reshape(n, -1).copy()
    whole = own + np.bincount(a, w, n) + np.bincount(b, w, n)

    def of(y):
        o = whole[:, None] * y
        for k in range(y.shape[1]):
            o[:, k] -= np.bincount(a, w * y[b, k], n) + np.bincount(b, w * y[a, k], n)
        return o
    r = says - of(x)
    z = r / whole[:, None]
    p, rz = z, (r * z).sum(0)
    goal = 1e-10 * np.maximum((says * says / whole[:, None]).sum(0), 1e-300)
    for _ in range(most):
        q = of(p)
        go = rz / np.maximum((p * q).sum(0), 1e-300)
        x += go * p
        r -= go * q
        z = r / whole[:, None]
        new = (r * z).sum(0)
        if (new <= goal).all():
            break
        p = z + new / np.maximum(rz, 1e-300) * p
        rz = new
    return x


def _gathered(x, f, e, w, u, long):
    """How much shorter the skin gets at each point where it is most pushed together, a share, evened over some triangles; and a number that grows by a metre a metre that way."""
    a, b = x[f[:, 1]] - x[f[:, 0]], x[f[:, 2]] - x[f[:, 0]]
    da, db = u[f[:, 1]] - u[f[:, 0]], u[f[:, 2]] - u[f[:, 0]]
    n = np.cross(a, b)
    size = np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-30)
    s = a / np.maximum(np.linalg.norm(a, axis=1, keepdims=True), 1e-30)
    t = np.cross(n / size, s)
    # How far each goes, by the way along s and t, and of that what only stretches.
    ax, bx, by = (a * s).sum(1), (b * s).sum(1), (b * t).sum(1)
    by = np.where(np.abs(by) < 1e-12, 1e-12, by)
    gs = da / np.maximum(ax, 1e-12)[:, None]
    gt = (db - bx[:, None] * gs) / by[:, None]
    p, q, m = (gs * s).sum(1), (gt * t).sum(1), ((gs * t).sum(1) + (gt * s).sum(1)) / 2
    off = np.hypot((p - q) / 2, m)
    low = (p + q) / 2 - off
    turn = .5 * np.arctan2(m, (p - q) / 2) + np.pi / 2
    way = s * np.cos(turn)[:, None] + t * np.sin(turn)[:, None]
    way *= np.where((way * u[f].mean(1)).sum(1) < 0, -1, 1)[:, None]
    less = np.clip(-low, 0, .6)
    size = size[:, 0]
    # By point, evened: folds follow the push at large, not each triangle's.
    k = len(x)
    at = lambda y: np.bincount(f.reshape(-1), np.repeat(y * size, 3), k)           # noqa: E731
    many = np.maximum(at(np.ones(len(f))), 1e-30)
    own = many / 6
    o = np.stack([at(less), *(at(less * way[:, j]) for j in range(3))], 1) / many[:, None]
    o = _eased(e, w, own / (3 * long) ** 2, own[:, None] / (3 * long) ** 2 * o, o, 200)
    less, go = np.maximum(o[:, 0], 0), o[:, 1:]
    much = np.linalg.norm(go, axis=1)
    go = go / np.maximum(much, 1e-30)[:, None]
    i, j = e.T
    count = w * (.5 * (much[i] + much[j]) + 1e-3 * max(float(much.max()), 1e-30))
    want = count * (((go[i] + go[j]) / 2) * (x[j] - x[i])).sum(1)
    phase = _eased(e, count, own * 1e-6 * float(count.mean()) / float(own.mean()), np.bincount(j, want, k) - np.bincount(i, want, k), np.zeros(k))[:, 0]
    return less, phase


def _two(x, name, n):
    """A shape as how far each point goes half way and all the way, (2, n, 3)."""
    x = np.asarray(x, np.float32)
    if x.shape == (n, 3):
        x = np.stack([x / 2, x])
    if x.shape != (2, n, 3) or not np.isfinite(x).all():
        raise Wrong(f"shape {name} is {x.shape}, and it is ({n}, 3), how far each point goes, or (2, {n}, 3), half way and all the way" if x.shape != (2, n, 3) else f"shape {name} has a number that is none", "made of this very mesh: after fewer() and unwrap()")
    return x


def _along_with(v, by, c, share, p):
    """How far places go that ride on corners c (k, 3) of a skin whose points go by (2, n, 3), each turned as its triangle turns."""
    def frame(x):
        a, b = x[:, 1] - x[:, 0], x[:, 2] - x[:, 0]
        n = np.cross(a, b)
        o = np.stack([a, np.cross(n, a), n], 2)
        return o / np.maximum(np.linalg.norm(o, axis=1, keepdims=True), 1e-30)
    was, goes = frame(v[c]), (np.abs(by[:, c]).max((0, 2, 3)) > 0)
    o, foot = np.zeros((2, len(p), 3), np.float32), np.einsum("nk,nkj->nj", share, v[c])
    for i in (0, 1):
        to = v[c[goes]] + by[i][c[goes]]
        turn = frame(to) @ was[goes].transpose(0, 2, 1)
        o[i][goes] = np.einsum("nk,nkj->nj", share[goes], to) + np.einsum("nij,nj->ni", turn, (p - foot)[goes]) - p[goes]
    return o


def _keyed(shapes, clips, n):
    """Shapes and clips as a file has them: one that goes round, by the corner of half way, is two, "blink" and "blink_mid", for a file's shapes go straight."""
    o, bent = {}, {}
    for k, x in (shapes or {}).items():
        half, whole = _two(x, k, n)
        o[k], mid = whole, half - whole / 2
        if np.abs(mid).max(initial=0) > .01 * np.abs(whole).max(initial=0):
            o[k + "_mid"] = bent[k] = mid
    done = {}
    for c, x in (clips or {}).items():
        done[c] = x
        if not isinstance(x, dict) or not x.get("shapes"):
            continue
        x = done[c] = dict(x)
        for k in x["shapes"]:
            if k not in o:
                raise Wrong(f"clip {c} has the shape {k}, and there " + (f"are {', '.join(shapes)}" if shapes else "is none"), "m.shapes first")
        x["shapes"] = {k: np.asarray(y, np.float32).reshape(-1) for k, y in x["shapes"].items()}
        x["shapes"].update({k + "_mid": 4 * y * (1 - y) for k, y in list(x["shapes"].items()) if k in bent and k + "_mid" not in x["shapes"]})
        many = {len(y) for y in x["shapes"].values()} | {len(x[k]) for k in ("turn", "move") if x.get(k) is not None}
        if len(many) != 1:
            raise Wrong(f"clip {c}: its shapes, turn and move are {', '.join(map(str, sorted(many)))} frames long, and one clip has as many of each")
    return o, done


def _other_side(name):
    """arm_l is arm_r in a mirror, and LeftHand RightHand."""
    to = {"l": "r", "L": "R", "left": "right", "Left": "Right", "LEFT": "RIGHT"}
    to.update({b: a for a, b in list(to.items())})
    return re.sub(r"(?<![A-Za-z0-9])[lrLR](?![A-Za-z0-9])|(?<=[a-z0-9])[LR]$|(?<![A-Za-z])(?:left|right)(?![a-z])|(?:Left|Right)(?![a-z])|LEFT|RIGHT", lambda m: to[m[0]], name)


def _put_along(m, of, how):
    """What `of` is collided with and its named places, moved, turned, made larger or turned over with it, to those of m."""
    L, d = _f64(how)[:, :3], _f64(how)[:, 3]
    over = np.linalg.det(L) < 0
    for h in of.hulls:
        m.hulls.append(h.copy(v=(_f64(h.v) @ L.T + d).astype(np.float32), f=h.f[:, ::-1] if over else h.f))
    u, _, w = np.linalg.svd(L)
    turn = u @ w
    across = int(np.diag(turn).argmin()) if over else None
    for n, x in of.sockets.items():
        two = np.ndim(x[0]) > 0
        at, r = _f64(x[0] if two else x), _matrix(_quat(x[1] if two else (0, 0, 0)), (0, 0, 0))[:3, :3]
        r = turn @ r @ np.diag([-1 if k == across else 1 for k in range(3)])
        at, r = (tuple(round(float(y), k) + 0. for y in z) for z, k in ((L @ at + d, 6), (_degrees(r), 4)))
        m.sockets.setdefault(_other_side(n) if across == 0 else n, (at, r) if any(r) else at)


def _put(m, how):
    """Bones, clips and the names of shapes of a mesh whose points were moved, turned, made larger or turned over, as (3, 4) has it. Left and right change their names in a mirror across x."""
    L, over, lent = how[:, :3], None, {n for n, c in m.clips.items() if m.lent.get(n) is c}
    u, _, w = np.linalg.svd(L)
    turn, flip = u @ w, np.ones(3)
    if np.linalg.det(L) < 0:
        over = int(np.diag(turn).argmin())
        flip = np.where(np.arange(3) == over, 1, -1)          # of a turn's axis
        turn = turn * np.where(np.arange(3) == over, -1, 1)
    other = _other_side if over == 0 else str
    m.shapes = {other(n): x for n, x in m.shapes.items()}
    if (b := m.bones) is None:
        return
    was = np.stack([_matrix(q, (0, 0, 0))[:3, :3] for q in b.turn])
    x, y, z, w = (_f64(b.turn) * [*flip, 1]).T
    a = _turn(turn)
    now = np.stack([a[3] * x + a[0] * w + a[1] * z - a[2] * y, a[3] * y - a[0] * z + a[1] * w + a[2] * x, a[3] * z + a[0] * y - a[1] * x + a[2] * w, a[3] * w - a[0] * x - a[1] * y - a[2] * z], 1)
    is_ = np.stack([_matrix(q, (0, 0, 0))[:3, :3] for q in now])
    moves = np.stack([is_[p].T @ L @ was[p] if p >= 0 else L for p in b.up])        # a move is in the axes of the bone before
    names = [other(n) for n in b.names]
    order, up = np.arange(len(names)), b.up
    if names != b.names and set(names) == set(b.names):
        # Both sides are there: each name stays in its place, and holds the other side.
        k = np.array([names.index(n) for n in b.names])
        back = np.argsort(k)
        v = np.array([back[b.up[i]] if b.up[i] >= 0 else -1 for i in k])
        if (v < np.arange(len(v))).all():
            order, names, up = k, list(b.names), v
            m.joints = back[np.asarray(m.joints)]
    m.bones = Bones(names, up, (_f64(b.at) @ L.T + how[:, 3])[order], now[order])
    for n, c in m.clips.items():
        c = dict(c) if isinstance(c, dict) else {"turn": c}
        if c.get("turn") is not None:
            t = np.asarray(c["turn"])
            c["turn"] = (t * (flip if t.shape[-1] == 3 else [*flip, 1])).astype(np.float32)[:, order]
        if c.get("move") is not None:
            c["move"] = np.einsum("bij,fbj->fbi", moves, np.asarray(c["move"])).astype(np.float32)[:, order]
        if c.get("shapes"):
            c["shapes"] = {other(k): x for k, x in c["shapes"].items()}
        m.clips[n] = c
    m.lent = {n: m.clips[n] for n in lent}


def _one_skeleton(a, b):
    """Two meshes on the bones of both: those of one name that stand alike are one bone. What either lacks stands still in its clips."""
    p, q = a.bones, b.bones
    both = [n for n in p.names if n in q.names]
    off = [n for n in both if np.abs(p.at[i := p.names.index(n)] - q.at[j := q.names.index(n)]).max() > 1e-4 * max(float(np.ptp(p.at, axis=0).max()), 1e-3) or abs(float(p.turn[i] @ q.turn[j])) < .9999
           or (p.names[p.up[i]] if p.up[i] >= 0 else None) != (q.names[q.up[j]] if q.up[j] >= 0 else None)]
    if off or not both:
        raise Wrong("each of them has other bones" + (f", and {', '.join(off[:4])} in both, but not in one place" if off else ""), "one.hung(other) gives it those of the other")
    names = p.names + [n for n in q.names if n not in p.names]
    new = [j for j, n in enumerate(q.names) if n not in p.names]
    bones = Bones(names, [*p.up, *(names.index(q.names[q.up[j]]) if q.up[j] >= 0 else -1 for j in new)], np.concatenate([p.at, q.at[new]]), np.concatenate([p.turn, q.turn[new]]))
    out, clips = [], {}
    for m in (a, b):
        to = np.array([names.index(n) for n in m.bones.names])
        own = m._own_clips()
        for n, c in m.clips.items():
            c, was = dict(c) if isinstance(c, dict) else {"turn": c}, clips.get(n, (None, {}))[1]
            for k, still in (("turn", (0, 0, 0, 1)), ("move", (0, 0, 0))):
                x = c.get(k)
                if x is None:
                    continue
                x = _quat(x) if k == "turn" and np.shape(x)[-1] == 3 else np.asarray(x, np.float32)
                o = was[k].copy() if np.shape(was.get(k))[:1] == x.shape[:1] else np.tile(np.float32(still), (len(x), len(names), 1))
                o[:, to if m is a else to[new]] = x if m is a else x[:, new]
                c[k] = o
            clips[n] = (n in own or clips.get(n, (False,))[0], {**c, **{k: x for k, x in was.items() if k not in c}, **({"shapes": {**c.get("shapes", {}), **was.get("shapes", {})}} if c.get("shapes") or was.get("shapes") else {})})
        out.append(m.copy(bones=bones, joints=to[np.asarray(m.joints)], clips={}, lent={}))
    out[0].clips = {n: c for n, (_, c) in clips.items()}
    out[0].lent = {n: c for n, (own, c) in clips.items() if not own}
    return out


def _bent(m, by):
    """The points of a mesh with its bones moved so, (bones, 3, 4)."""
    x = np.c_[m.v, np.ones(len(m.v))]
    return sum(np.asarray(m.weights)[:, k, None] * np.einsum("nij,nj->ni", by[np.asarray(m.joints)[:, k]], x) for k in range(np.shape(m.weights)[1]))


def _drawn(v, e, long):
    """How many times as long as at rest the edges are, all but the worst in a thousand; and at which point."""
    much = np.linalg.norm(v[e[:, 0]] - v[e[:, 1]], axis=1) / long
    q = np.quantile(much, .999)
    return q, e[np.abs(much - q).argmin(), 0]


def _edges(m, but=None):
    e = np.unique(np.sort(np.concatenate([m.f[:, :2], m.f[:, 1:], m.f[:, ::2]]), 1), axis=0)
    e = e if but is None else e[~but[e[:, 0]]]
    long = np.linalg.norm(m.v[e[:, 0]] - m.v[e[:, 1]], axis=1)
    return e[long > 5e-4], long[long > 5e-4]


def _strained(m, by, at, on):
    """Of one that is worn, in words: plates that bend, and cloth drawn out at a joint, each at its worst moment. by: how the bones have moved in each pose but the first of `at`. Skin is drawn out too where an arm is raised: cloth is told of when it is half as much again as what it lies on."""
    says, piece = [], _pieces(np.unique(np.round(_f64(m.v), 6) + 0., axis=0, return_inverse=True)[1].reshape(-1)[m.f], len(m.v))[
        np.unique(np.round(_f64(m.v), 6) + 0., axis=0, return_inverse=True)[1].reshape(-1)]
    hard = [i for i, n in enumerate(m.mats) if np.ndim(x := m.looks.get(n, {}).get("metal", 0)) == 0 and x >= .5 and not any(k in n.lower() for k in ("mail", "chain"))]
    stiff = np.zeros(len(m.v), bool)
    stiff[m.f[np.isin(m.mat, hard)]] = True
    dense = np.asarray(m.weights) * 1.
    alone = (dense.max(1) > .9999)
    e, long = _edges(m, stiff)
    worst, bends = (0, 0, 0), {}
    for k in range(len(by)):
        v = _bent(m, by[k])
        for p in np.unique(piece[stiff & ~alone]):
            on = np.flatnonzero(piece == p)
            a, b = m.v[on] - m.v[on].mean(0), v[on] - v[on].mean(0)
            u, _, w = np.linalg.svd(a.T @ b)
            u[:, -1] *= np.sign(np.linalg.det(u @ w))
            off = np.linalg.norm(a @ (u @ w) - b, axis=1)
            if off.max() > bends.get(p, (0,))[0]:
                bends[p] = off.max(), k + 1, on[off.argmax()]
        if len(e):
            q, i = _drawn(v, e, long)
            if q > worst[0]:
                worst = q, k + 1, i
    of = lambda i: m.mats[m.mat[(m.f == i).any(1).argmax()]] if (m.f == i).any() else m.mats[0]
    where = lambda i: tuple(round(float(x), 3) for x in m.v[i])
    for off, k, i in sorted((x for x in bends.values() if x[0] > .001), key=lambda x: -x[0])[:4]:
        says.append(f"{of(i)}, a plate, is bent by {off * 1e3:.2g} mm in {at[k][0]} at {at[k][1]:.2f} s, near {where(i)}. Fix: plate.hung(body, \"the bone it sits on\"), or lames, each on its own")
    q, k, i = worst
    if q > 2.5 and q > 1.5 * (usual := _drawn(_bent(on, by[k - 1]), *_edges(on))[0]):
        says.append(f"{of(i)} is drawn out {q:.1f} times (what it lies on {usual:.1f}) in {at[k][0]} at {at[k][1]:.2f} s, near {where(i)}. Fix: more triangles and room there; a part that lies near two limbs at once hangs on both: "
                    "piece by piece, each .hung() on the part of the body it is over")
    return says


_LIMBS = [(a + s, b + s) for s in ("_l", "_r") for a, b in (("upperarm", "lowerarm"), ("lowerarm", "hand"), ("thigh", "calf"), ("calf", "foot"))]
_TRUNK = ["pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05"]
_MESH, _FAR, _APART, _SOFT = .045, 1.4, .12, 1.2      # an edge of the coarse cloth, metres; how many times that where a farther version of the mesh is shown; from how far off two layers never meet; and how much farther than its own length from where it is held a point may get: it swings to both sides
_bodies = {}


def _ways(many):
    """So many directions, even all round."""
    k = np.arange(many) + .5
    up, turn = np.arccos(1 - 2 * k / many), np.pi * (1 + 5 ** .5) * k
    return np.c_[np.cos(turn) * np.sin(up), np.sin(turn) * np.sin(up), np.cos(up)]


def _nearest(p, q, many=400):
    """Of each p the nearest of the points q, and how far."""
    at, far, s = np.empty(len(p), int), np.empty(len(p)), (q * q).sum(1)
    for i in range(0, len(p), many):
        d = s - 2 * p[i:i + many] @ q.T
        at[i:i + many] = d.argmin(1)
    return at, np.linalg.norm(p - q[at], axis=1)


def _capsule(p, a, b):
    """The capsule, thick and thin at its ends, that lies nearest to points round the line a b: its ends and radii."""
    on = (b - a) / np.linalg.norm(b - a)
    u = np.cross(on, [1, .2, .1])
    u /= np.linalg.norm(u)
    way = np.zeros((8, 6))      # each end to its two sides, and the radii: along the bone it stays
    way[:3, 0] = way[3:6, 2] = u
    way[:3, 1] = way[3:6, 3] = np.cross(on, u)
    way[6, 4] = way[7, 5] = 1
    x = np.r_[a, b, .07, .05]

    def off(x):
        d = x[3:6] - x[:3]
        t = np.clip((p - x[:3]) @ d / (d @ d), 0, 1)
        return np.linalg.norm(p - x[:3] - t[:, None] * d, axis=1) - x[6] - t * (x[7] - x[6])
    for _ in range(12):
        r = off(x)
        j = np.stack([(off(x + way[:, i] * 1e-4) - r) / 1e-4 for i in range(6)], 1)
        x = x + way @ np.linalg.lstsq(j.T @ j + 1e-5 * len(p) * np.eye(6), -j.T @ r, rcond=None)[0]
    return x[:3], x[3:6], x[6], x[7]


def _off_shapes(shapes, p):
    """How far points are out of the nearest of the shapes; less than 0: in one."""
    best, ways = np.full(len(p), np.inf), _ways(120)
    for s in shapes:
        if "p" in s:
            o = (p @ ways.T - (s["p"] @ ways.T).max(0)).max(1)
        else:
            d = s["b"] - s["a"]
            t = np.clip((p - s["a"]) @ d / (d @ d), 0, 1)
            o = np.linalg.norm(p - s["a"] - t[:, None] * d, axis=1) - s["r"][0] - t * (s["r"][1] - s["r"][0])
        best = np.minimum(best, o)
    return best


def _shapes(body):
    """What cloth hits of a body: a capsule or two about each limb and a hull about each part of the trunk, by its bones; of a skeleton with other names hulls all over."""
    v, key = _f64(body.v), zlib.crc32(np.float32(body.v).tobytes() + np.float32(body.weights).tobytes())
    if key in _bodies:
        return _bodies[key]
    names, up, at = list(body.bones.names), np.asarray(body.bones.up), _f64(body.bones.at)
    j, w = np.asarray(body.joints), np.asarray(body.weights)
    if {a for a, _ in _LIMBS} <= set(names):
        big = {names.index(n) for n in [a for a, _ in _LIMBS] + _TRUNK + [n + s for n in ("hand", "foot", "clavicle") for s in ("_l", "_r")] + ["neck_01"] if n in names}
    else:
        # A bone with little of the body goes with the one it hangs on.
        has = np.bincount(j.reshape(-1), w.reshape(-1), len(names))
        big = set()
        for i in range(len(names) - 1, -1, -1):
            if has[i] > .015 * len(v) or up[i] < 0:
                big.add(i)
            else:
                has[up[i]] += has[i]
    to = np.arange(len(names))
    for i in range(len(names)):
        while to[i] >= 0 and to[i] not in big:
            to[i] = up[to[i]]
    share = np.stack([(w * (to[j] == k)).sum(1) for k in sorted(big)], 1)
    own, all_, ways = np.array(sorted(big))[share.argmax(1)], [], _ways(60)
    hips = []
    for a, b in _LIMBS:
        if a not in names or b not in names:
            continue
        a_, b_ = at[names.index(a)], at[names.index(b)]
        q, d = v[own == names.index(a)], b_ - a_
        t = (q - a_) @ d / (d @ d)
        # A thigh begins lower down, or its round end would stand out at the hip: what is above goes with the pelvis. No hulls here, though they lie closer: a hull puts what got into it out by its nearest
        # face, and where two of them overlap that is the way into the other; a capsule always puts it outward.
        top = .2 if a[:-2] == "thigh" and "pelvis" in names else 0.
        if top:
            hips.append(q[t < top])
        q, a_ = q[(t > top - .05) & (t < 1.05)], a_ + top * d
        d = b_ - a_
        if len(q) < 50:
            continue
        q = q[::max(1, len(q) // 1500)]
        o = q - a_ - ((q - a_) @ d / (d @ d))[:, None] * d
        o = (o - o.mean(0)) @ np.linalg.svd(o - o.mean(0), full_matrices=False)[2][0]
        r, best = np.percentile(np.abs(o), 95), None
        # One, or two side by side where one would stand out too far: a calf, a thigh.
        for sets in ([q], [q[o > -.35 * r], q[o < .35 * r]]):
            s = [dict(zip("abr", (x, y, np.array([r0, r1])))) for x, y, r0, r1 in (_capsule(z, a_, b_) for z in sets)]
            off = _off_shapes(s, q)
            more = np.percentile(off, 98) - .003
            for x in s:
                x["r"] = x["r"] + more
            deep = -np.percentile(off - more, 20)
            if best is None or deep < .75 * best[0]:
                best = deep, s
        all_ += [{"bone": a, **x} for x in best[1]]
    for i in sorted(big):
        if names[i] not in _TRUNK and all_ and names[i] in {x for y in _LIMBS for x in y} | {"clavicle_l", "clavicle_r", "neck_01"} or (own == i).sum() < 50:
            continue
        q = np.concatenate([v[own == i]] + hips * (names[i] == "pelvis"))
        all_.append({"bone": names[i], "p": q[np.unique((q @ ways.T).argmax(0))]})
    if len(_bodies) > 4:
        _bodies.clear()
    _bodies[key] = all_
    return all_


def _rims(f):
    """The open edges of a sheet, each as its triangle goes along it."""
    e = np.concatenate([f[:, :2], f[:, 1:], f[:, [2, 0]]])
    _, i, n = np.unique(np.sort(e, 1), axis=0, return_inverse=True, return_counts=True)
    return e[n[i.reshape(-1)] == 1]


def _both(f):
    e = np.unique(np.sort(np.concatenate([f[:, :2], f[:, 1:], f[:, [2, 0]]]), 1), axis=0)
    return np.concatenate([e, e[:, ::-1]])


def _coarser(v, f, h):
    """A sheet of even triangles, h along an edge, over an open sheet, its corners and slits kept: (which of its points, triangles)."""
    n, e, rim = len(v), _both(f), _rims(f)
    to, back = np.full(n, -1), np.full(n, -1)
    to[rim[:, 0]], back[rim[:, 1]] = rim[:, 1], rim[:, 0]
    seeds, left = [], set(rim[:, 0].tolist())
    while left:
        i, loop = min(left), []
        while i in left:
            left.discard(i)
            loop.append(i)
            i = int(to[i])
        p, m = v[loop], len(loop)
        step = np.linalg.norm(np.roll(p, -1, 0) - p, axis=1)
        # Turned over a stretch, so that a saw's teeth are no corners.
        w = max(1, int(round(h * .5 / max(step.mean(), 1e-9))))
        a, b = p - np.roll(p, w, 0), np.roll(p, -w, 0) - p
        c = (a * b).sum(1) / np.maximum(np.linalg.norm(a, axis=1) * np.linalg.norm(b, axis=1), 1e-12)
        c = np.where(c < .64, -c, -9)
        most = np.max([np.roll(c, k) for k in range(-min(w, m - 1), min(w, m - 1) + 1)], 0)
        corner = []
        for k in np.flatnonzero((c > -9) & (c >= most)):
            if not corner or step[corner[-1]:k].sum() > .4 * h:
                corner.append(int(k))
        corner = corner or [0]
        s = np.r_[0, np.cumsum(step)]
        if s[-1] <= 0:
            continue
        for x, y in zip(corner, corner[1:] + [corner[0] + m]):
            long = (s[y] if y < m else s[-1] + s[y - m]) - s[x]
            k = max(int(round(long / h)), 1 if len(corner) > 1 else 3)
            seeds += [loop[int(np.abs(s[:-1] - (s[x] + long * q / k) % s[-1]).argmin())] for q in range(k)]
    if not seeds:
        seeds = [0]
    seeds, all_ = [], list(dict.fromkeys(seeds))
    for i in all_:
        # Where a slit ends its corners crowd; its two sides, as near to each other, hang together only round its end.
        close = [k for k in seeds if ((v[k] - v[i]) ** 2).sum() < (.3 * h) ** 2]
        if close:
            t = f[(((v[f] - v[i]) ** 2).sum(-1) < (.45 * h) ** 2).all(1)]
            near = _pieces(t, n)
            if any(near[k] == near[i] for k in close):
                continue
        seeds.append(i)
    fixed = len(seeds)
    area = np.bincount(f.reshape(-1), np.repeat(np.linalg.norm(np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]]), axis=1) / 6, 3), n)

    e = e[np.argsort(e[:, 0], kind="stable")]
    from_, many, beside = np.searchsorted(e[:, 0], np.arange(n)), np.bincount(e[:, 0], minlength=n), e[:, 1]

    def owned():
        """By point the seed it is nearest to along the sheet, and how far. A point that stayed as it was last time has told its neighbours already."""
        own, far = np.full(n, -1), np.full(n, np.inf)
        own[seeds], far[seeds], at, new = np.arange(len(seeds)), 0, v[seeds], np.unique(seeds)
        for _ in range(400):
            k = many[new]
            a = beside[np.repeat(from_[new] - np.cumsum(k) + k, k) + np.arange(k.sum())]
            b = np.repeat(own[new], k)
            d = np.linalg.norm(v[a] - at[b], axis=1)
            good = d < far[a] - 1e-12
            a, b, d = a[good], b[good], d[good]
            if not len(a):
                break
            s = np.lexsort((b, d, a))
            a, b, d = a[s], b[s], d[s]
            first = np.r_[True, a[1:] != a[:-1]]
            new = a[first]
            own[new], far[new] = b[first], d[first]
        return own, far
    own, far = owned()
    for _ in range(60):
        k = np.flatnonzero((far > .72 * h) & (own >= 0))
        k = k[np.argsort(-far[k], kind="stable")]
        if not len(k):
            break
        while len(k):
            seeds.append(int(k[0]))
            k = k[np.linalg.norm(v[k] - v[k[0]], axis=1) > 1.02 * h]
        own, far = owned()
    for _ in range(12):
        on = np.flatnonzero(own >= 0)
        w = np.maximum(np.bincount(own[on], area[on], len(seeds)), 1e-30)
        mid = np.stack([np.bincount(own[on], (area * v[:, k])[on], len(seeds)) for k in range(3)], 1) / w[:, None]
        s = on[np.lexsort((np.linalg.norm(v[on] - mid[own[on]], axis=1), own[on]))]
        new = s[np.r_[True, own[s][1:] != own[s][:-1]]]
        new[:fixed] = seeds[:fixed]
        if (new == seeds).all():
            break
        seeds = new.tolist()
        own, far = owned()
    t = own[f]
    t = t[(t >= 0).all(1) & (t[:, 0] != t[:, 1]) & (t[:, 1] != t[:, 2]) & (t[:, 0] != t[:, 2])]
    _, i = np.unique(np.sort(t, 1), axis=0, return_index=True)
    return np.array(seeds), t[np.sort(i)]


def _halved(v, f, h):
    """With every edge over h halved until none is, and of each new point the first of the two it lies between."""
    of = np.arange(len(v))
    for _ in range(8):
        e = np.sort(np.concatenate([f[:, :2], f[:, 1:], f[:, [2, 0]]]), 1)
        u, i = np.unique(e, axis=0, return_inverse=True)
        if np.linalg.norm(v[u[:, 0]] - v[u[:, 1]], axis=1).max() <= h or len(f) > 200000:
            break
        m = i.reshape(3, -1).T + len(v)
        v, of = np.concatenate([v, v[u].mean(1)]), np.concatenate([of, of[u[:, 0]]])
        f = np.concatenate([np.c_[f[:, 0], m[:, 0], m[:, 2]], np.c_[m[:, 0], f[:, 1], m[:, 1]], np.c_[m[:, 2], m[:, 1], f[:, 2]], m])
    return v, f, of


def _ribbon(v, held, h):
    """A strip through a solid thing that hangs, from where it is held to its far end, that it goes with as one: (points, triangles)."""
    a, far = v[held].mean(0), np.linalg.norm(v - v[held].mean(0), axis=1)
    d = v[far > np.percentile(far, 85)].mean(0) - a
    d /= np.linalg.norm(d)
    q = v - a - ((v - a) @ d)[:, None] * d
    w = np.linalg.svd(q - q.mean(0), full_matrices=False)[2][0]
    w = w - d * (w @ d)
    w /= np.linalg.norm(w)
    o, s = np.cross(d, w), (v - a) @ d
    n = max(2, int(np.ceil(np.ptp(s) / h)))
    p = []
    for r in np.linspace(s.min(), s.max(), n + 1):
        near = v[np.abs(s - r) <= np.maximum(np.ptp(s) / n * .75, np.abs(s - r).min())] - a
        x, wide = near @ w, .45 * max(np.ptp(near @ w), .02)
        mid = a + d * r + o * (near @ o).mean() + w * (x.min() + x.max()) / 2
        p += [mid - w * wide, mid + w * wide]
    i = 2 * np.arange(n)
    return np.array(p), np.concatenate([np.c_[i, i + 1, i + 2], np.c_[i + 1, i + 3, i + 2]])


def _slung(v, f, free):
    """How far each point of a sheet is along it from where it is held."""
    e = _both(f)
    long, way = np.linalg.norm(v[e[:, 0]] - v[e[:, 1]], axis=1), np.where(free > 0, np.inf, 0)
    for _ in range(3000):
        was = way.copy()
        np.minimum.at(way, e[:, 1], was[e[:, 0]] + long)
        if (was == way).all():
            break
    return np.where(np.isfinite(way), way, 0)


def _swings(o, on, loose, stiff):
    """`o` with what an engine swings it by: a coarse cloth for each of its pieces that is loose, held where the piece is, and in words what of it cannot swing as it was meant to."""
    n = len(o.v)
    loose = np.asarray(loose, np.float64)
    if loose.ndim == 0:
        loose = np.full(n, float(loose))
    if loose.shape != (n,) or not np.isfinite(loose).all() or loose.min() < 0 or loose.max() > 1:
        raise Wrong(f"hung(loose=) is {loose.shape}" + (f", {loose.min():.3g} to {loose.max():.3g}" if loose.size else "") + f", and it is ({n},), 0 to 1 for each point, or True where it swings", "coat.hung(body, whole=False, loose=coat.v[:, 2] < .95)")
    if not isinstance(stiff, (int, float, np.number)) or not .05 <= stiff <= 20:
        raise Wrong(f"hung(stiff=) is {stiff!r}, and it is one number for the piece: .1 silk, 1 wool, 10 leather")
    if not (loose > 0).any():
        raise Wrong("hung(loose=): no point of it is loose", "heights are in metres: coat.v[:, 2] < .95")
    if not (loose == 0).any():
        raise Wrong("hung(loose=): all of it is loose, so nothing holds it up", "0 where it is sewn, pinned or belted: loose=cloak.v[:, 2] < cloak.v[:, 2].max() - .03")
    says, name = [], ", ".join(o.mats)
    x, first, to = np.unique(np.round(_f64(o.v), 5) + 0., axis=0, return_index=True, return_inverse=True)
    to = to.reshape(-1)
    free = np.zeros(len(x))
    np.maximum.at(free, to, loose)
    f = to[np.asarray(o.f)]
    side = o.__dict__.get("side")
    front = None
    if isinstance(side, np.ndarray) and side.shape == (n,) and (side > 0).any() and (side < 0).any():
        front = (side[o.f] > 0).all(1)
    f, front = (y[(f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 0] != f[:, 2])] if y is not None else None for y in (f, front))
    piece = _pieces(f, len(x))
    big = np.linalg.norm(np.cross(x[f[:, 1]] - x[f[:, 0]], x[f[:, 2]] - x[f[:, 0]]), axis=1) / 2
    size = np.bincount(piece[f[:, 0]], big, len(x))
    # What is thick is no cloth: a pouch, its flap and its strap hang as one where they touch.
    full = np.bincount(piece[f[:, 0]], np.einsum("ij,ij->i", x[f[:, 0]], np.cross(x[f[:, 1]], x[f[:, 2]])) / 6, len(x))
    open_ = np.zeros(len(x), bool)
    open_[piece[_rims(f)]] = True
    solid = [] if front is not None else [p for p in np.flatnonzero(size > 0) if not open_[p] and 2 * abs(full[p]) > .012 * size[p]]
    most = max((size[p] for p in solid), default=0)
    solid, part = set(solid), sorted((p for p in np.flatnonzero(size > 0) if size[p] <= most), key=lambda p: -size[p])[:40] if solid else []
    dots = [np.unique(np.round(q[np.unique(g)] / .01), axis=0) * .01 for q, g, _ in (_halved(x, f[piece[f[:, 0]] == p], .015) for p in part)]
    for i, a in enumerate(part):
        for k, b in enumerate(part[:i]):
            if piece[a] != piece[b] and {piece[a], piece[b]} & solid and _nearest(dots[i], dots[k])[1].min() < .018:
                solid |= {piece[a], piece[b]}
                piece[piece == piece[a]] = piece[b]
    solid = {piece[p] for p in solid}
    size = np.bincount(piece[f[:, 0]], big, len(x))
    some = np.flatnonzero((np.bincount(piece, free, len(x)) > 0) & (size > 0))
    # Buttons, laces and hems of their own go with the cloth they lie on.
    some = some[np.argsort(-size[some], kind="stable")]
    main = [p for p in some if size[p] >= .05 * size[some[0]]]
    lost = [p for p in main if not (free[piece == p] == 0).any()]
    where = lambda p: tuple(round(float(y), 3) for y in p)
    if lost:
        q = x[(piece == lost[0]) & (free > 0)]
        says.append(f"{name}: {f'{len(lost)} loose pieces hang' if len(lost) > 1 else 'a loose piece hangs'} on nothing, near {where(q[q[:, 2].argmax()])}, and would fall: it goes with the nearest cloth. Fix: loose=0 where it is sewn on, or one piece with what holds it")
    main = [p for p in main if p not in lost]
    if len(main) > 24:
        says.append(f"{name}: {len(main)} loose pieces are more than a game swings on one figure: the {24} largest do, the others go with them. Fix: a fringe or straps on one strip of cloth that swings")
        main = main[:24]
    if not main:
        o.told = _shown({"wrong": says})
        return o
    skin, at_skin = _f64(on.v), _f64(on.normals(180).n if on.n is None else on.n)
    by_point = np.zeros_like(skin)
    np.add.at(by_point, np.asarray(on.f).reshape(-1), at_skin.reshape(-1, 3))
    by_point /= np.maximum(np.linalg.norm(by_point, axis=1, keepdims=True), 1e-9)
    h, sheets = _MESH, ([], [])
    for p in main:
        t = f[piece[f[:, 0]] == p]
        closed = p in solid
        if front is not None and front[piece[f[:, 0]] == p].any():
            t, closed = t[front[piece[f[:, 0]] == p]], False
        elif not closed and not len(_rims(t)):
            # Of cloth with two sides the outer one: what looks away from the skin.
            mid, look = x[t].mean(1), np.cross(x[t[:, 1]] - x[t[:, 0]], x[t[:, 2]] - x[t[:, 0]])
            out = np.einsum("ij,ij->i", look, mid - skin[_nearest(mid, skin)[0]]) > 0
            if out.any():
                t = t[out]
                of = _pieces(t, len(x))[t[:, 0]]
                t = t[of == np.bincount(of).argmax()]
        used = np.unique(t)
        q, g = x[used], np.searchsorted(used, t)
        if closed:
            two = [(*_ribbon(q, free[used] == 0, long), None) for long in (.03, .06)]
            two = [(q, g, used[_nearest(q, x[used])[0]]) for q, g, _ in two]
        else:
            q, g, of = _halved(q, g, h * .6)
            wide = h * max(1, (np.linalg.norm(np.cross(q[g[:, 1]] - q[g[:, 0]], q[g[:, 2]] - q[g[:, 0]]), axis=1).sum() / 2 / (.87 * h * h * 1500)) ** .5)
            two = [(q[i], t, used[of[i]]) for i, t in (_coarser(q, g, wide * k) for k in (1, _FAR))]
        if not len(two[0][1]):
            continue
        for sheet, (q, g, of) in zip(sheets, two if len(two[1][1]) else two[:1] * 2):
            near, _ = _nearest(q, skin)
            look = np.zeros_like(q)
            c = np.cross(q[g[:, 1]] - q[g[:, 0]], q[g[:, 2]] - q[g[:, 0]])
            for k in range(3):
                np.add.at(look, g[:, k], c)
            if (look * (q - skin[near])).sum() < 0:
                g = g[:, ::-1]
            sheet.append((q, g + sum(len(y[0]) for y in sheet), free[of], first[of]))
    (v, g, free_, of), far_ = ([np.concatenate(y) for y in zip(*sheet)] for sheet in sheets)
    e, way = _both(g), _slung(v, g, free_)
    near, far = _nearest(v, skin)
    deep = -np.einsum("ij,ij->i", v - skin[near], by_point[near])
    alone = _pieces(g[(free_[g] > 0).all(1)], len(v)) if (free_[g] > 0).all(1).any() else np.arange(len(v))
    high = []
    for p in np.unique(alone[free_ > 0]):
        on_ = (alone == p) & (free_ > 0)
        if on_.sum() < 3:
            continue
        rim = np.unique(e[on_[e[:, 0]] & (free_[e[:, 1]] == 0), 1])
        q = v[on_]
        if len(rim) and q[:, 2].max() > v[rim, 2].max() + .06:
            high.append((q[:, 2].max() - v[rim, 2].max(), q[q[:, 2].argmax()]))
    tight = (free_ > 0) & (far < .008) & (way > .06)
    if tight.sum() > .12 * (free_ > 0).sum():
        q = v[tight]
        says.append(f"{name}: {100 * tight.sum() / (free_ > 0).sum():.0f}% of what is loose lies within 8 mm of the skin, as near {where(q[_nearest(q.mean(0)[None], q)[0][0]])}: too tight to swing, it only costs time. Fix: loose=0 there, or a wider cut")
    if high:
        much, q = max(high, key=lambda x: x[0])
        says.append(f"{name}: it is loose up to {much * 1e2:.0f} cm above what holds it, near {where(q)}, and folds down there. Fix: loose=0 from the belt or the seam up")
    bad = (free_ > 0) & (deep > .004) & (far < .05)
    if bad.any():
        i = np.where(bad, deep, 0).argmax()
        says.append(f"{name}: it hangs up to {deep[i] * 1e3:.2g} mm inside the body where it is loose, near {where(v[i])}, and jumps out of it when the game begins. Fix: more room there, until all of it begins outside")
    k = len(o.sways) + 1
    both = [{"v": v, "f": g, "swing": np.where(free > 0, _SOFT * free * way, 0), "j": np.asarray(o.joints)[of], "w": np.asarray(o.weights)[of]} for v, g, free, of, way in ((v, g, free_, of, way), (*far_, _slung(*far_[:3])))]
    o.sways = [*o.sways, {**both[0], "stiff": float(stiff), "on": on, "far": both[1]}]
    o.loose = loose
    o.sway = np.full(n, k)
    o.told = _shown({"wrong": says})
    return o


def _own_stuffs(m, mats, far=None):
    """An engine leads all of a material by one coarse cloth: what swings gets materials of its own where others have the same, in farther versions too. (The mesh, mats, far)."""
    own = []
    by = np.asarray(m.sway)[np.asarray(m.f)[:, 0]]
    names, mat, mats, looks = list(m.mats), np.asarray(m.mat).copy(), dict(mats or {}), dict(m.looks)
    for i, n in enumerate(m.mats):
        for k in np.unique(by[mat == i])[1:]:
            new = next(x for x in (f"{n}_{j}" for j in range(2, 999)) if x not in names)
            mat[(mat == i) & (by == k)] = len(names)
            names.append(new)
            own.append((n, k, new))
            mats.update({new: mats[n]} if n in mats else {})
            looks.update({new: looks[n]} if n in looks else {})
    if not own:
        return m, mats or None, far
    if far is not None:
        far = [x.copy() for x in (far if isinstance(np.atleast_1d(far)[0], Mesh) else m.far(far))]
        for x in far:
            of = x.__dict__.get("whence")
            of = of[0][np.arange(len(x.v)), of[1].argmax(1)] if of is not None and len(of[0]) == len(x.v) else _nearest(_f64(x.v), _f64(m.v))[0]
            by, was, x.mats = np.asarray(m.sway)[of][np.asarray(x.f)[:, 0]], np.asarray(x.mat).copy(), list(x.mats)
            x.mat = was.copy()
            for n, k, new in own:
                on = (was == x.mats.index(n)) & (by == k) if n in x.mats else np.zeros(len(was), bool)
                if on.any():
                    x.mat[on] = len(x.mats)
                    x.mats.append(new)
    return m.copy(mat=mat, mats=names, looks=looks), mats, far


def _layers(sways):
    """How many of the others each of them lies over: by where it hangs, not by the order they were added in."""
    many = len(sways)
    over, beside = np.zeros((many, many), bool), np.zeros((many, many), bool)
    for a in range(many):
        v, f = sways[a]["v"], sways[a]["f"]
        n, c = np.zeros_like(v), np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
        for k in range(3):
            np.add.at(n, f[:, k], c)
        n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
        rim = np.zeros(len(v), bool)
        rim[_rims(f).reshape(-1)] = True
        for b in range(many):
            if a != b:
                i, far = _nearest(sways[b]["v"], v)
                near = far < .08
                beside[b, a] = near.any()
                near &= ~rim[i]     # what is past an edge is neither over nor under
                over[b, a] = near.sum() > 1 and np.median(((sways[b]["v"] - v[i]) * n[i]).sum(1)[near]) > 0
    # Two that only lie side by side, a pouch at the edge of a cloak: what hangs from higher up is the outer.
    top = np.array([x["v"][:, 2].max() for x in sways])
    over |= (beside | beside.T) & ~over.T & (top[:, None] > top) 
    over &= ~(over & over.T & (np.arange(many)[:, None] < np.arange(many)))
    at = np.zeros(many, int)
    for _ in range(many):
        at = np.where(over, at[None] + 1, 0).max(1).clip(0, many)
    return at


def _swung(m, stem):
    """What an engine swings it by, beside its .glb: the coarse cloths in one file with bones, and in words what they hit and how stiff they are."""
    file, name = f"{stem}_Swing.glb", f"{stem}_Swing.json"
    if not m.sways:
        try:
            with open(_real(name)) as f:
                if json.load(f).get("own") is True:
                    _gone([file, name])
        except (OSError, ValueError):
            pass
        return []
    s, b = m.sways, m.bones
    many, s = len(s), [*s, *({**x["far"], "stiff": x["stiff"]} for x in s)]
    names = [f"Swing_{i % many + 1}{'_far' * (i >= many)}" for i in range(2 * many)]
    at = np.cumsum([0] + [len(x["v"]) for x in s])
    v, swing = np.concatenate([x["v"] for x in s]), np.concatenate([x["swing"] for x in s])
    most = max(float(np.ceil(swing.max() * 20) / 20), .05)
    shapes = list(_shapes(s[0]["on"]))
    # A plate is hit too, unless cloth lies in it at rest: under it, or it on the cloth.
    fixed = (np.asarray(m.weights).max(1) > .9999) & (np.asarray(m.sway) == 0)
    if fixed.any():
        piece, ways = _pieces(np.asarray(m.f), len(m.v)), _ways(60)
        for p in np.unique(piece[fixed]):
            on = np.flatnonzero(piece == p)
            if not fixed[on].all() or np.ptp(m.v[on], 0).max() < .06 or len(np.unique(np.asarray(m.joints)[on, np.asarray(m.weights)[on].argmax(1)])) > 1:
                continue
            q = _f64(m.v[on])
            q = {"bone": b.names[np.asarray(m.joints)[on[0], np.asarray(m.weights)[on[0]].argmax()]], "p": q[np.unique((q @ ways.T).argmax(0))]}
            if not (_off_shapes([q], v[swing > .01]) < -.002).any():
                shapes.append(q)
    # Two layers are only kept apart where they are near each other: that is most of what swinging costs.
    piece, alone = np.repeat(np.arange(len(s)), np.diff(at)), np.ones(len(v))
    for i in range(many):
        others = v[(piece < many) & (piece != i)]
        if len(others):
            alone[piece == i] = _nearest(v[piece == i], others)[1] > _APART
    say = np.clip(np.c_[1 - swing / most, np.repeat([np.log10(x["stiff"] * 10) / 2 for x in s], np.diff(at)), alone], 0, 1)
    say = np.where(say <= .04045, say / 12.92, ((say + .055) / 1.055) ** 2.4)      # an engine keeps a colour bent, and hands it on as it kept it
    _job("write", [{"v": v.astype(np.float32), "f": np.concatenate([x["f"] + k for x, k in zip(s, at)]).astype(np.uint32), "mat": np.repeat(np.arange(len(s), dtype=np.uint32), [len(x["f"]) for x in s])},
                   {"says": np.float32(np.c_[say, np.ones(len(v))]), "up": b.up, "at": b.at, "turn": b.turn, "j": np.concatenate([x["j"] for x in s]).astype(np.int64), "w": np.concatenate([x["w"] for x in s]).astype(np.float32)}],
         path=file, name=os.path.basename(stem) + "_Swing", mats=names, materials=None, sharp=180, bones=b.names, clips=[], shapes=[], clip=[])
    cm = lambda p: np.round(np.asarray(p) * [100, -100, 100], 3).tolist()       # as the engine has it
    by, layer = np.asarray(m.sway)[np.asarray(m.f)[:, 0]], _layers(m.sways)
    with open(_real(name), "w") as f:
        json.dump({"own": True, "file": os.path.basename(file), "most_cm": round(most * 100, 2), "points": int(at[many]), "free": int((swing[:at[many]] > 0).sum()),
                   "pieces": [{"sim": names[i], "far": names[many + i], "slots": [m.mats[k] for k in np.unique(np.asarray(m.mat)[by == i + 1])], "stiff": x["stiff"], "layer": int(layer[i])} for i, x in enumerate(m.sways)],
                   "shapes": [{"bone": x["bone"], **({"p": cm(x["p"])} if "p" in x else {"a": cm(x["a"]), "b": cm(x["b"]), "r": np.round(x["r"] * 100, 2).tolist()})} for x in shapes]}, f)
    return [file, name]


def _evenly(t, asked, least):
    """Frames a second, and how many, by which every key lies on a frame; and by how much the worst one misses, in seconds."""
    last = float(t[-1])
    if last <= 0:
        return asked or 30., 1, 0.
    d = np.diff(np.r_[0., t])
    d = d[d > 1e-5]
    one = 1 / float(d.min()) if len(d) else 1 / last
    one = max(round(last * one), 1) / last if abs(last * one - round(last * one)) < .02 * max(1, last * one ** .5) else one
    off = lambda fps: float(np.abs(t * fps - np.rint(t * fps)).max())          # noqa: E731
    for fps in [asked or 0, *(x * k for k in range(1, 31) for x in (float(round(one)), one)), 24., 25., 30., 48., 50., 60., 90., 100., 120., 144., 240.]:
        if (fps == asked or fps >= least) and 1 <= fps <= 240 and round(last * fps) < 36000 and off(fps) < .01:
            return fps, int(round(last * fps)) + 1, 0.
    many = int(np.clip(np.ceil(last * 120), 1, 35999))
    return many / last, many + 1, off(many / last) * last / many


def _moved(a, b, place, numbers, shapes, above, scale, says):
    """A clip of a .glb as write() takes one: from how the bones stand, turned about their own axes and moved in those of the one each hangs on, a frame on every key. None: it moves
    nothing. shapes: the names of those of each node, in order; above: how what each bone hangs on in the file stands; says(what): that cannot come along."""
    on, face, odd = [], [], {}
    for c in a.get("channels", []):
        k, path, s = c["target"].get("node"), c["target"]["path"], a["samplers"][c["sampler"]]
        if k in place and path in ("rotation", "translation"):
            on.append((k, path, s))
        elif k in shapes and path == "weights":
            face.append((shapes[k], s))
        elif k not in place or np.abs(numbers(s["output"]) - _f64(scale(k))).max() > 1e-4:
            x = None if k is None else numbers(s["output"])
            if x is None or np.ptp(x, axis=0).max() > 1e-6:
                odd["what grows or shrinks" if path == "scale" and k in place else "what moves without being a bone"] = 1
    for x in odd:
        says(x)
    times = {s["input"]: numbers(s["input"]).reshape(-1).astype(np.float64) for s in [*(x[2] for x in on), *(x[1] for x in face)]}
    if not times:
        return None
    bent = any(s.get("interpolation") in ("CUBICSPLINE", "STEP") for s in [*(x[2] for x in on), *(x[1] for x in face)])
    extras = a["extras"] if isinstance(a.get("extras"), dict) else {}
    fps = extras.get("fps")
    fps, many, off = _evenly(np.unique(np.concatenate(list(times.values()))), float(fps) if isinstance(fps, (int, float)) and 1 <= fps <= 240 else None, 30 if bent else 10)
    if off > 1e-3:
        says(f"keys at no even times, up to {off * 1e3:.1g} ms beside a frame,")
    at = np.arange(many) / fps
    rest = [_matrix(q, p) for q, p in zip(b.turn, b.at)]
    hangs = [np.linalg.inv(rest[u]) if u >= 0 else np.eye(4) for u in b.up]
    rest = [h @ r for h, r in zip(hangs, rest)]
    C = np.array([[1., 0, 0, 0], [0, 0, -1, 0], [0, 1, 0, 0], [0, 0, 0, 1]])
    turn, move = np.tile(np.float32([0, 0, 0, 1]), (many, len(b), 1)), np.zeros((many, len(b), 3), np.float32)

    def sampled(s, each=None):
        """What a sampler says at each frame, (frames, numbers)."""
        t, x, how = times[s["input"]], numbers(s["output"]).astype(np.float64), s.get("interpolation", "LINEAR")
        cubic = how == "CUBICSPLINE"
        x = x.reshape(len(t), 3 if cubic else 1, -1)
        mid = x[:, 1 if cubic else 0]
        i = np.searchsorted(t, at + .02 / fps, "right").clip(1, max(len(t) - 1, 1)) - 1
        if how == "STEP":
            return mid[np.searchsorted(t, at + .02 / fps, "right").clip(1) - 1]
        n = np.minimum(i + 1, len(t) - 1)
        long = np.maximum(t[n] - t[i], 1e-9)[:, None]
        k = np.clip((at - t[i])[:, None] / long, 0, 1)
        if cubic:
            return (2 * k ** 3 - 3 * k ** 2 + 1) * mid[i] + (k ** 3 - 2 * k ** 2 + k) * long * x[i, 2] + (3 * k ** 2 - 2 * k ** 3) * mid[n] + (k ** 3 - k ** 2) * long * x[n, 0]
        if each != "turn":
            return mid[i] * (1 - k) + mid[n] * k
        p, q = (y / np.maximum(np.linalg.norm(y, axis=1, keepdims=True), 1e-12) for y in (mid[i], mid[n]))
        d = (p * q).sum(1, keepdims=True)
        q, a_ = np.where(d < 0, -q, q), np.arccos(np.clip(np.abs(d), 0, 1))
        s_ = np.maximum(np.sin(a_), 1e-9)
        return np.where(a_ < 1e-4, p * (1 - k) + q * k, (np.sin((1 - k) * a_) * p + np.sin(k * a_) * q) / s_)
    for node, path, s in on:
        k = place[node]
        # From the axes of what it hangs on in the file, its size too, into those of the bone it hangs on here.
        to = hangs[k] @ C @ above[node]
        if path == "translation":
            move[:, k] = sampled(s) @ to[:3, :3].T + to[:3, 3] - rest[k][:3, 3]
            continue
        x = sampled(s, "turn")
        x /= np.maximum(np.linalg.norm(x, axis=1, keepdims=True), 1e-12)
        to = to[:3, :3] @ C[:3, :3].T
        x[:, 1], x[:, 2] = -x[:, 2], x[:, 1].copy()
        e, f, g, h = x.T
        for a_, b_, c, d in (_turn(to / np.maximum(np.linalg.norm(to, axis=0), 1e-30)), _turn(rest[k][:3, :3]) * [-1, -1, -1, 1]):
            e, f, g, h = d * e + a_ * h + b_ * g - c * f, d * f - a_ * g + b_ * h + c * e, d * g + a_ * f - b_ * e + c * h, d * h - a_ * e - b_ * f - c * g
        turn[:, k] = np.stack([e, f, g, h], 1)
    much = {}
    for names, s in face:
        x = sampled(s)
        much.update({n: np.float32(x[:, k]) for k, n in enumerate(names) if not (n.endswith("_mid") and n[:-4] in names)})
    return {"turn": turn, "move": move, "fps": fps, **({"shapes": much} if much else {}), **({"loop": True} if extras.get("loop") else {})}


# ---- what has to work
def _spun(way, degrees):
    """Turned about a line of length one, (.., 3, 3)."""
    x, y, z = way
    k = np.array([[0, -z, y], [z, 0, -x], [-y, x, 0]])
    a = np.radians(np.asarray(degrees, np.float64))[..., None, None]
    return np.eye(3) + np.sin(a) * k + (1 - np.cos(a)) * (k @ k)


class _Went:
    """What came of works.go(): hits, crosses, near, reach, wrong; print it."""
    def __init__(self):
        self.hits, self.crosses, self.near, self.reach, self.wrong, self._says = [], [], {}, {}, [], []

    def __bool__(self):
        """Nothing hits, and all is reached."""
        return not self.wrong

    def __repr__(self):
        return "\n".join([*self.wrong, *self._says])


class works:
    """Parts that turn on a pin or slide, each a mesh where it lies: ra.works({"stock": a, "lever": b, "claw": c, "bolt": d}, pins={"lever": ((x, y, z), (1, 0, 0)), "claw": (..)},
    slides={"bolt": (0, 1, 0)}, on={"claw": "lever"}). A pin: a place on its line and the line's way, right-handed; a slide: its way. on: what rides on what, a part with no pin of its own too (a knob on
    a lever). A name with no mesh may have a pin or a slide, for one that does both: pins={"bolt": ..}, slides={"run": ..}, on={"bolt": "run"}.
    w.go({"lever": 130})  what happens on the way; w.at({"lever": 90})  the whole as it is then, a mesh; w.view({"lever": [0, 60, 130]}, "left")  side by side; w.mesh  with a bone for each."""
    def __init__(self, parts, pins=None, slides=None, on=None):
        pins, slides, on = pins or {}, slides or {}, on or {}
        if not isinstance(parts, dict) or not parts:
            raise Wrong('works(parts) is {"stock": mesh, "lever": mesh, ..}')
        for n, m in parts.items():
            if not isinstance(m, Mesh):
                raise Wrong(f"works: {n} is {type(m).__name__}, and each part is a mesh", "low[low.mat == 2] is some triangles of one")
            if m.bones is not None:
                raise Wrong(f"works: {n} has bones already, and here each part is stiff")
            m.right()
        self.parts, self.on, self._ways = dict(parts), dict(on), {}
        known = [*parts, *(n for n in (*pins, *slides) if n in on.values())]
        for what, l in (("pins", pins), ("slides", slides), ("on", on), ("on", dict.fromkeys(on.values()))):
            for n in l:
                if n not in known:
                    raise Wrong(f"works: {what} has {n!r}, and there are {', '.join(known)}", "a name with no mesh is one that something else is on")
        if two := [n for n in pins if n in slides]:
            raise Wrong(f"works: {two[0]} has a pin and a slide", f'the slide under a name of its own, slides={{"{two[0]}_run": way}}, and on={{"{two[0]}": "{two[0]}_run"}}')
        for n, x in pins.items():
            try:
                at, way = (_f64(y) for y in x)
                good = at.shape == way.shape == (3,) and np.isfinite([at, way]).all() and np.linalg.norm(way) > 0
            except (TypeError, ValueError):
                good = False
            if not good:
                raise Wrong(f"works: the pin of {n} is ((x, y, z), (1, 0, 0)), a place on its line and the line's way")
            self._ways[n] = (at, _one(way))
        for n, x in slides.items():
            x = _f64(x)
            if x.shape != (3,) or not np.isfinite(x).all() or not np.linalg.norm(x) > 0:
                raise Wrong(f"works: the slide of {n} is the way it goes, (0, 1, 0)")
            self._ways[n] = (None, _one(x))
        self._order, left = [], list(dict.fromkeys([*known]))
        while left:
            now = [n for n in left if on.get(n) is None or on[n] in self._order]
            if not now:
                raise Wrong(f"works: {' and '.join(left[:3])} are on each other")
            self._order += now
            left = [n for n in left if n not in now]
        lo, hi = zip(*(m.bounds() for m in parts.values()))
        self._size = float(np.linalg.norm(np.max(hi, 0) - np.min(lo, 0)))
        says = []
        for n, (at, way) in self._ways.items():
            if at is not None and n in parts:
                off = _f64(parts[n].v) - at
                off = np.linalg.norm(off - (off @ way)[:, None] * way, axis=1)
                if off.min() > .5 * np.linalg.norm(np.ptp(parts[n].v, axis=0)):
                    says.append(f"works: the pin of {n} is at {_at(at)}, {_far(off.min())} from the nearest of it: it goes round that in the air")
        self.told = _shown({"wrong": says} if says else {})

    def _keys(self, moves, lists):
        """Each move as a row of numbers, all as long."""
        if not isinstance(moves, dict) or not moves:
            raise Wrong('how they move is {"lever": 130, "bolt": .05}: degrees about a pin, metres along a slide')
        o = {}
        for n, x in moves.items():
            if n not in self._ways:
                raise Wrong(f"{n} does not move: there is {', '.join(self._ways) or 'no pin and no slide'}")
            try:
                x = _f64(x)
            except (TypeError, ValueError):
                x = _f64([[]])
            if x.ndim > (1 if lists else 0) or not x.size or not np.isfinite(x).all():
                raise Wrong(f"{n}: {'a number, (from, to), or as many as you like on the way' if lists else 'one number'}, {'degrees' if self._ways[n][0] is not None else 'metres'}")
            if self._ways[n][0] is None and np.abs(x).max() > 20 * self._size:
                raise Wrong(f"{n} slides {np.abs(x).max():g} metres, and all of it is {self._size:.2g} m long")
            o[n] = np.atleast_1d(x)
        return o

    def _poses(self, rows, many):
        """Where each part is, (many, 4, 4) by name."""
        o = {}
        for n in self._order:
            x = np.tile(np.eye(4), (many, 1, 1))
            if n in rows:
                at, way = self._ways[n]
                if at is None:
                    x[:, :3, 3] = rows[n][:, None] * way
                else:
                    x[:, :3, :3] = _spun(way, rows[n])
                    x[:, :3, 3] = at - x[:, :3, :3] @ at
            up = self.on.get(n)
            o[n] = x if up is None else o[up] @ x
        return o

    def _named(self, moves):
        return ", ".join(f"{n} at {round(x) + 0:d}\u00b0" if self._ways[n][0] is not None else f"{n} at {x * 1e3:.3g} mm" for n, x in moves.items())

    def go(self, moves, meant=(), reach=None, hair=None):
        """All the way from how they lie, or from a to b, or through as many as you give, all at once, the one your hand moves first: w.go({"lever": 130, "claw": (0, -40)}). What goes into what is said: from where to where, how deep, and the place
        on each as it was made. What touches where it touched at the start is no news (a pin in its hole), nor is meant=["pin", ("claw", "string")], a part or two. reach={"claw": "string"}: it is said if it does
        not get there; either may be a place: {"claw": ((x, y, z) on it, "string" | (x, y, z))}. hair=: how deep is nothing, metres. A piece with an open edge, a straw, a leaf, a sheet of paper, has no inside: closed
        pieces beside it in its part are judged by themselves, and what it crosses is in o.crosses, without how deep. Of two such sheets nothing is known.
        o.hits [{"part", "into", "deep", "moves": where deepest, "at": which place that is then, "on": (on the one, on the other), "first": the same where they meet, "from": [(moves, moves), ..]}], o.near {(part, other): (metres, moves)} the narrowest place where it does not hit,
        within a tenth of the whole's size; printed are the three narrowest, where nothing hits. o.crosses [{"part": whose sheet, "into", "moves", "at", "on", "from"}],
        o.reach {"claw": (metres, moves)}; print(o) says all."""
        keys, parts = self._keys(moves, True), list(self.parts)
        keys = {n: np.r_[0, x] if len(x) == 1 else x for n, x in keys.items()}
        rows = lambda s: {n: np.interp(s, np.linspace(0, 1, len(x)), x) for n, x in keys.items()}     # noqa: E731
        hair = self._size / 2500 if hair is None else float(hair)
        if not 0 < hair < self._size:
            raise Wrong(f"go: hair is {hair:g}, and it is metres, over 0")
        fine = self._size / 600
        lots = _f64([[m.v[:, k].min() if c >> k & 1 else m.v[:, k].max() for k in range(3)] for m in self.parts.values() for c in range(8)]).reshape(-1, 8, 3)
        goes = lambda o: np.stack([np.einsum("sij,cj->sci", o[n][:, :3, :3], lots[i]) + o[n][:, None, :3, 3] for i, n in enumerate(parts)], 1)      # noqa: E731
        long_ = np.linalg.norm(np.diff(goes(self._poses(rows(np.linspace(0, 1, 721)), 721)), axis=0), axis=-1).sum(0).max()
        wide = max([np.abs(np.diff(x)).sum() for n, x in keys.items() if self._ways[n][0] is not None], default=0)
        many = int(min(max(long_ / fine, 2 * wide, 2) + 1, 6000))
        went = rows(np.linspace(0, 1, many))
        pose, where = self._poses(went, many), lambda i: {n: float(x[i]) for n, x in went.items()}
        meshes, names = [m._arrays() for m in self.parts.values()], list(parts)
        for a in meshes:
            for k in set(a) - {"v", "f"}:
                del a[k]
        def body(x, of):
            """The number of a part, or of a place on one as a grain of its own."""
            if isinstance(x, str):
                if x not in parts:
                    raise Wrong(f"go: reach has {x!r}, and there are {', '.join(parts)}")
                return parts.index(x)
            try:
                x = _f64(x)
            except (TypeError, ValueError):
                x = np.zeros(0)
            if x.shape != (3,) or not np.isfinite(x).all():
                raise Wrong('go: reach is {"claw": "string"}, or a place for either: {"claw": ((x, y, z) on it, (x, y, z))}')
            v = np.float32([(1, 1, 1), (-1, -1, 1), (-1, 1, -1), (1, -1, -1)]) * hair * .02 + x
            meshes.append({"v": v.astype(np.float32), "f": np.uint32([(0, 1, 3), (0, 2, 1), (0, 3, 2), (1, 2, 3)])})
            names.append(of)
            return len(names) - 1
        pairs, want = [], {}
        for n, x in (reach or {}).items():
            if n not in parts:
                raise Wrong(f"go: reach has {n!r}, and there are {', '.join(parts)}")
            two = isinstance(x, (tuple, list)) and len(x) == 2
            want[n] = len(pairs), x[1] if two else x
            pairs.append((body(x[0], n) if two else parts.index(n), body(want[n][1], None), 2))
        alone, both = set(), {frozenset((n, x)) for n, (_, x) in want.items() if isinstance(x, str)}
        for x in [meant] if isinstance(meant, str) else meant:
            for n in [x] if isinstance(x, str) else x:
                if n not in parts:
                    raise Wrong(f"go: meant has {n!r}, and there are {', '.join(parts)}")
            (alone.add if isinstance(x, str) else both.add)(x if isinstance(x, str) else frozenset(x))
        deep = {n: sum(x in keys for x in (n, *self._over(n))) for n in parts}
        for i, a in enumerate(parts):
            for k, b in enumerate(parts[:i]):
                if {a, b} & alone or frozenset((a, b)) in both:
                    continue
                rel = np.linalg.inv(pose[b]) @ pose[a]
                if np.abs(np.einsum("sij,cj->sci", (rel - np.eye(4))[:, :3, :3], lots[i]) + rel[:, None, :3, 3]).max() > hair * .1:
                    pairs.append((i, k, 1) if deep[a] >= deep[b] else (k, i, 1))
        o = _Went()
        if not pairs:
            o._says.append("nothing else is beside it, or all that is, is meant")
            return o
        still = np.tile(np.eye(4), (many, 1, 1))
        steps = np.stack([still if n is None else pose[n] for n in names], 1)[:, :, :3].reshape(many, len(names), 12)
        g = _job("turns", [*meshes, {"pose": steps, "pair": np.int64(pairs)}], hair=hair, fine=fine, far=.1 * self._size)["arrays"]
        for (i, k, what), (first, worst, near, got, *cross), into in zip(pairs, g["is"], g["in"].reshape(len(pairs), many)):
            a, b = names[i], names[k]
            then = lambda x: (lambda s: (where(s), (pose[a][s] @ np.r_[x[2:5], 1])[:3]))(int(x[0]))      # noqa: E731
            if what == 2:
                n, to = next((n, x) for n, (j, x) in want.items() if pairs[j] == (i, k, what))
                if got[0] < 0:
                    continue
                o.reach[n] = float(got[1]), then(got)[0]
                to = to if isinstance(to, str) else _at(to)
                if got[1] > 2 * hair:
                    o.wrong.append(f"{n} does not reach {to}: nearest with {self._named(then(got)[0])}, and {_far(got[1])} off; there {n}'s {_at(got[2:5])} is at {_at(then(got)[1])}")
                else:
                    o._says.append(f"{n} reaches {to} with {self._named(then(got)[0])}")
                continue
            def spans(bit):
                on = np.flatnonzero(into & bit)
                return [(where(x[0]), where(x[-1])) for x in np.split(on, np.flatnonzero(np.diff(on) > 1) + 1)]
            for x, bit, (one, other) in zip(cross, (2, 4), ((a, b), (b, a))):
                if x[0] >= 0:
                    on = (x[2:5].copy(), x[5:8].copy())
                    o.crosses.append({"part": one, "into": other, "moves": then(x)[0], "from": spans(bit), "at": then(x)[1], "on": on if bit == 2 else on[::-1]})
            if worst[0] >= 0:
                o.hits.append({"part": a, "into": b, "deep": float(worst[1]), "moves": then(worst)[0], "from": spans(1), "at": then(worst)[1],
                               "first": (first[2:5].copy(), first[5:8].copy()), "on": (worst[2:5].copy(), worst[5:8].copy())})
            elif near[0] >= 0:
                o.near[a, b] = float(near[1]), then(near)[0]
        o.hits.sort(key=lambda h: -h["deep"])
        lead = next((n for n in went if np.ptp(went[n]) > 0), next(iter(went)))        # the first named is the hand's
        # Of all that moves only what carries one of the two is named.
        def mine(h, a, b):
            own = {n: x for n, x in h.items() if n in {a, b, *self._over(a), *self._over(b)}}
            return self._named({n: x for n, x in own.items() if np.ptp(went[n]) > 0} or own or h)
        def spanned(h):
            """By what moves while they are in one another: the hand's if it does, else the first that carries one of the two."""
            a, b = h["part"], h["into"]
            by = next((n for n in (lead, *went) if n in {a, b, *self._over(a), *self._over(b)} and any(x[n] != y[n] for x, y in h["from"])), lead)
            says = lambda x: self._named({by: x[by]})[len(by) + 4:]      # noqa: E731
            l = list(dict.fromkeys(f"{says(x)} to {says(y)}" if says(x) != says(y) else says(x) for x, y in h["from"]))
            return f"{by} at {' and '.join(l[:3])}{' ..' if len(l) > 3 else ''}"
        for h in o.hits:
            a, b = h["part"], h["into"]
            o.wrong.append(f"{a} goes into {b}, {_far(h['deep'])} deep with {mine(h['moves'], a, b)}: its {_at(h['on'][0])} in {b}'s {_at(h['on'][1])}, as made; in it with {spanned(h)}, first its {_at(h['first'][0])}")
        for h in o.crosses:
            a, b = h["part"], h["into"]
            o.wrong.append(f"an open sheet of {a} crosses {b} with {spanned(h)}: its {_at(h['on'][0])} in {b}'s {_at(h['on'][1])}, as made")
        if not o.wrong:
            o._says.append("nothing goes into anything on the whole way")
            for (a, b), (far, at) in sorted(o.near.items(), key=lambda x: x[1][0])[:3]:
                o._says.append(f"{a} goes by {b}, {_far(far)} off with {mine(at, a, b)}" if far > hair else f"{a} touches {b} with {mine(at, a, b)}")
        # What is worst; all stands in o.wrong.
        _shown({"wrong": [*o.wrong[:5], *([f"go: {len(o.wrong) - 5} more in o.wrong"] if len(o.wrong) > 5 else [])]})
        return o

    def _over(self, n):
        """What it is on, and what that is on."""
        while (n := self.on.get(n)) is not None:
            yield n

    def at(self, moves):
        """All of it as it is then, one still mesh: to look at, or to write."""
        rows = self._keys(moves, False)
        o, all_ = self._poses(rows, 1), None
        for n, m in self.parts.items():
            x = o[n][0]
            m = m.copy(v=(_f64(m.v) @ x[:3, :3].T + x[:3, 3]).astype(np.float32), n=None if m.n is None else (_f64(m.n) @ x[:3, :3].T).astype(np.float32), t=None)
            all_ = m if all_ is None else all_ + m
        return all_

    def view(self, moves, view=None, near=None, **options):
        """The picture of it then, as m.view() draws it; lists: one beside the other, all from one place: w.view({"lever": [0, 60, 130]}, "left", near=[x, y, z, .3])."""
        rows = self._keys(moves, True)
        many = max(len(x) for x in rows.values())
        for n, x in rows.items():
            if len(x) not in (1, many):
                raise Wrong(f"view: {n} has {len(x)} places and another has {many}")
        all_ = [self.at({n: x[i % len(x)] for n, x in rows.items()}) for i in range(many)]
        if near is None and many > 1:
            lo, hi = np.min([m.v.min(0) for m in all_], 0), np.max([m.v.max(0) for m in all_], 0)
            near = [*((lo + hi) / 2).tolist(), float(np.linalg.norm(hi - lo))]
        if many > 1 and not isinstance(near, str) and np.shape(near) in ((3,), (4,), (6,)):
            # near looks at the skin nearest to a place, which moves: a grain at the place itself keeps all of them in step.
            grain = next(iter(self.parts.values()))[[0]]
            grain.v = np.float32((grain.v - grain.v.mean(0)) / max(np.ptp(grain.v, axis=0).max(), 1e-9) * self._size * 1e-5 + _f64(near)[:3])
            all_ = [m + grain for m in all_]
        return np.concatenate([m.view(view, **({} if near is None else {"near": near}), **options) for m in all_], 1)

    @property
    def mesh(self):
        """All of it in one mesh with a bone for each that moves, which stands on its pin and has the pin's way, or the slide's, as its own x: w.mesh.write("SK_Bow.glb"), .posed({"lever": (130, 0, 0)})."""
        base = "root" if "root" not in self._order else "base"
        names = [base, *(n for n in self._order if n in self._ways)]
        up, at, turn = [-1], [(0, 0, 0)], [(0, 0, 0, 1)]
        holds = lambda n: next((x for x in (n, *self._over(n)) if x in self._ways), base)        # noqa: E731
        for n in names[1:]:
            p, way = self._ways[n]
            if p is None:       # a slide's own place is the middle of what is on it
                p = np.mean([np.mean(m.bounds(), 0) for k, m in self.parts.items() if n in (k, *self._over(k))] or [(0, 0, 0)], 0)
            side = np.eye(3)[np.abs(way).argmin()]
            z = _one(np.cross(way, side))
            up.append(names.index(holds(self.on[n])) if n in self.on else 0)
            at.append(p)
            turn.append(_turn(np.stack([way, np.cross(z, way), z], 1)))
        b, all_ = Bones(names, up, at, turn), None
        for n, m in self.parts.items():
            m = m.copy(bones=b, joints=np.full((len(m.v), 4), names.index(holds(n))), weights=np.tile(np.float32([1, 0, 0, 0]), (len(m.v), 1)))
            all_ = m if all_ is None else all_ + m
        return all_


def _at(p):
    return f"({', '.join(f'{x:.3f}' for x in np.asarray(p, float) + 0.)})"


def _far(x):
    return f"{x * 1e3:.2g} mm" if x < .1 else f"{x * 1e2:.3g} cm" if x < 1 else f"{x:.3g} m"


# ---- a .glb there and back
_SOLID = ("UCX_", "UBX_", "USP_", "UCP_")
# What read() takes from a .glb, by its place in it, * any name and [] any of a list. All else is told, and what is of a material goes back into the file it is written to: a field that is new here and in no mesh is not lost in silence.
_TAKEN = [re.compile("".join({"*": "[^/]+", "**": ".*"}.get(x, re.escape(x)) for x in re.split(r"(\*\*|\*)", p)) + r"\Z") for p in """
asset/** accessors/** bufferViews/** buffers/** images/** textures/[]/source textures/[]/name textures/[]/sampler textures/[]/extensions/EXT_texture_webp/source samplers/** scene scenes/[]/nodes/[] scenes/[]/name extensionsUsed/[] extensionsRequired/[]
nodes/[]/name nodes/[]/mesh nodes/[]/skin nodes/[]/children/[] nodes/[]/translation/[] nodes/[]/rotation/[] nodes/[]/scale/[] nodes/[]/matrix/[] nodes/[]/weights/[] nodes/[]/extras/relay/strips
skins/[]/name skins/[]/joints/[] skins/[]/skeleton skins/[]/inverseBindMatrices
meshes/[]/name meshes/[]/weights/[] meshes/[]/extras/targetNames/[] meshes/[]/primitives/[]/mode meshes/[]/primitives/[]/indices meshes/[]/primitives/[]/material meshes/[]/primitives/[]/targets/[]/*
meshes/[]/primitives/[]/attributes/*
animations/[]/name animations/[]/samplers/[]/* animations/[]/channels/[]/sampler animations/[]/channels/[]/target/node animations/[]/channels/[]/target/path animations/[]/extras/fps animations/[]/extras/loop animations/[]/extras/events/**
materials/**""".split()]
# What a look has in words of its own, by the extension of glTF it stands in, and by which of a look's keys it is known to have stayed as it came.
_WORN = {"KHR_materials_transmission": (("glass",), {"transmissionFactor", "transmissionTexture"}), "KHR_materials_volume": (("glass", "depth", "inside"), {"thicknessFactor", "attenuationDistance", "attenuationColor"}),
         "KHR_materials_ior": (("ior",), {"ior"}), "KHR_materials_clearcoat": (("coat", "coat_rough"), {"clearcoatFactor", "clearcoatRoughnessFactor"}), "KHR_materials_sheen": (("sheen", "sheen_color"), {"sheenColorFactor", "sheenRoughnessFactor"}),
         "KHR_materials_diffuse_transmission": (("through", "sheer"), {"diffuseTransmissionFactor", "diffuseTransmissionColorFactor"}), "KHR_materials_emissive_strength": (("power",), {"emissiveStrength"})}
_HAIR = {"KHR_materials_anisotropy", "KHR_materials_specular", "KHR_materials_clearcoat", "KHR_materials_ior"}      # a strip's own light, which write() makes anew (stuff/dress.c)


def _spelled(x, at=""):
    """Every place in a .glb's words that has something in it, and what, lists as []."""
    if isinstance(x, dict) and x:
        for k, y in x.items():
            yield from _spelled(y, f"{at}/{k}" if at else k)
    elif isinstance(x, list) and x:
        for y in x:
            yield from _spelled(y, at + "/[]")
    else:
        yield at, x


def _light(x):
    return np.where(np.asarray(x) <= .04045, np.asarray(x) / 12.92, ((np.asarray(x) + .055) / 1.055) ** 2.4)


def _shade(x, digits=4):
    """One colour of a file, which is light, as a screen has it."""
    return tuple(round(float(y * 12.92 if y <= .0031308 else 1.055 * y ** (1 / 2.4) - .055), digits) for y in x)


def _by_number(x, by, light=False):
    """A picture times the number that stands beside it, one a channel: of a colour it is light that is so much less."""
    o = np.array(x)
    for k, y in enumerate(np.broadcast_to(np.atleast_1d(by), (o.shape[2] if o.ndim == 3 else 1,))):
        if y != 1:
            to = np.arange(256) / 255.
            to = _light(to) * y if light and k < 3 else to * y
            to = np.where(to <= .0031308, to * 12.92, 1.055 * np.maximum(to, 1e-9) ** (1 / 2.4) - .055) if light and k < 3 else to
            to = np.rint(np.clip(to, 0, 1) * 255).astype(np.uint8)
            if o.ndim == 3:
                o[..., k] = to[o[..., k]]
            else:
                o = to[o]
    return o


def _as_wide(x, like):
    """One channel at the size of another picture."""
    (h, w), (a, b) = like, x.shape
    if (h, w) == (a, b):
        return x
    if not h % a and not w % b:
        return np.repeat(np.repeat(x, h // a, 0), w // b, 1)
    at = [np.clip((np.arange(n) + .5) * m / n - .5, 0, m - 1) for n, m in ((h, a), (w, b))]
    (i, s), (j, t) = ((y.astype(int), y % 1) for y in at)
    i2, j2, s = np.minimum(i + 1, a - 1), np.minimum(j + 1, b - 1), s[:, None]
    x = x.astype(np.float32)
    return np.uint8(np.rint((x[i][:, j] * (1 - t) + x[i][:, j2] * t) * (1 - s) + (x[i2][:, j] * (1 - t) + x[i2][:, j2] * t) * s))


class _Came(dict):
    """A material as its file had it, in its look as "came": what no word of a look says goes back from here, and what the maker did not change stays as it was."""
    def __repr__(self):
        return f"<as its file had it{': ' + ', '.join(self['more']) if self.get('more') else ''}>"


def _look(m, image, raw, wraps):
    """A material of a .glb as write() takes one: every number that stands beside a picture is in the picture."""
    q, e, own = m.get("pbrMetallicRoughness", {}), m.get("extensions", {}), m.get("extras", {}).get("relay", {}) if isinstance(m.get("extras"), dict) else {}
    own = own if isinstance(own, dict) else {}
    strips, factor, blend = own.get("strips"), [*q.get("baseColorFactor", (1, 1, 1, 1)), 1][:4], m.get("alphaMode", "OPAQUE")
    said = {"rough": q.get("roughnessFactor", 1.), "metal": q.get("metallicFactor", 1.)} if set(m) - {"name", "extras"} else {}
    if "baseColorTexture" in q:
        x = image(q["baseColorTexture"])
        x = x[..., :3] if x.shape[2] == 4 and blend == "OPAQUE" else x        # glTF: then its alpha is nothing
        by = factor if blend == "MASK" or x.shape[2] == 4 else factor[:3]
        if by[-1] < 1 and len(by) == 4 and x.shape[2] == 3:
            x = np.concatenate([x, np.full(x.shape[:2] + (1,), 255, np.uint8)], -1)
        said["color"] = _by_number(x, by[:x.shape[2]], True) if any(y != 1 for y in by) else x
    elif "baseColorFactor" in q:
        said["color"] = _shade(factor[:3])
    if "normalTexture" in m:
        x, by = image(m["normalTexture"]), m["normalTexture"].get("scale", 1)
        if by != 1:
            y = (x[..., :3] / np.float32(127.5) - 1) * np.float32([by, by, 1])
            x = np.uint8(np.rint((y / np.maximum(np.linalg.norm(y, axis=-1, keepdims=True), 1e-6) * .5 + .5) * 255))
        said["normal"] = x
    both = q.get("metallicRoughnessTexture")
    if both:
        x = image(both, True)
        for k, c in (("rough", 1), ("metal", 2)):
            said[k] = 0. if said[k] == 0 else x[..., c] if said[k] == 1 else _by_number(x[..., c], said[k])
    if "occlusionTexture" in m:
        y = x if both and raw(both) == raw(m["occlusionTexture"]) else image(m["occlusionTexture"])
        y, by = y[..., 0], m["occlusionTexture"].get("strength", 1)
        said["ao"] = y if by == 1 else np.uint8(np.rint(255 - (255 - y.astype(np.float32)) * by))
        if both and y.shape != x.shape[:2]:
            # One picture holds the three.
            wide = tuple(np.maximum(y.shape, x.shape[:2]).tolist())
            said.update({k: _as_wide(said[k], wide) for k in ("ao", "rough", "metal") if np.ndim(said[k]) == 2})
    shine = [*m.get("emissiveFactor", (0, 0, 0))]
    if any(shine):
        if "emissiveTexture" in m:
            x = image(m["emissiveTexture"])[..., :3]
            said["glow"] = _by_number(x, shine, True) if any(y != 1 for y in shine) else x
        else:
            said["glow"] = _shade(shine)
    if blend == "MASK":
        said["cut"] = m.get("alphaCutoff", .5)
    if blend == "BLEND":
        if np.ndim(said.get("color")) == 3 and said["color"].shape[2] == 4 and not own.get("hair"):
            said["sheer"], said["color"] = 255 - said["color"][..., 3], said["color"][..., :3]
        elif factor[3] < 1 and np.shape(said.get("color"))[2:] != (4,):
            said["sheer"] = round(1 - factor[3], 4)
    if m.get("doubleSided"):
        said["two_sided"] = True
    if strips:
        said["strips"] = strips
    if own.get("soft") and "soft_on" not in own:
        said["soft"] = own["soft"]
    for have, of, what in (("KHR_materials_transmission", "transmissionFactor", "glass"), ("KHR_materials_clearcoat", "clearcoatFactor", "coat"), ("KHR_materials_clearcoat", "clearcoatRoughnessFactor", "coat_rough"), ("KHR_materials_ior", "ior", "ior"),
                           ("KHR_materials_emissive_strength", "emissiveStrength", "power"), ("KHR_materials_diffuse_transmission", "diffuseTransmissionFactor", "through")):
        if of in e.get(have, {}) and not (strips and "KHR_materials_specular" in e and have in _HAIR) and not (what == "through" and "sheer" in said):
            said[what] = e[have][of]
    if strips and "KHR_materials_specular" in e and np.ndim(said.get("color")) == 3:       # what of a hair's light is not as write() has it by itself, nor had it before it went by rough, somebody said
        own, its = _gleam(said, m.get("name", ""))[0], e.get("KHR_materials_clearcoat", {})
        its = {"coat": its.get("clearcoatFactor", 0), **({"coat_rough": its.get("clearcoatRoughnessFactor", 0)} if its else {}), "ior": e.get("KHR_materials_ior", {}).get("ior", 1.5), "specular": e["KHR_materials_specular"].get("specularFactor", 1)}
        if its != {"coat": .25, "coat_rough": .28, "ior": 1.9, "specular": .38}:
            said.update({k: x for k, x in its.items() if abs(x - own[k]) > .015})
    if said.get("coat_rough") is None and said.get("coat"):
        said["coat_rough"] = 0.
    if (most := max(nap := e.get("KHR_materials_sheen", {}).get("sheenColorFactor", (0,)))) > 0:
        said["sheen"], said["sheen_color"] = most, _shade((y / most for y in nap), 5)
    if "transmissionTexture" in e.get("KHR_materials_transmission", {}):
        x = image(e["KHR_materials_transmission"]["transmissionTexture"])[..., 0]
        said["glass"] = x if said.get("glass", 0) >= 1 else np.uint8(np.rint(x * float(said.get("glass", 0))))
    far = e.get("KHR_materials_volume", {})
    if "KHR_materials_transmission" in e and not far:
        said["depth"] = 0                       # a pane, in glTF
    if "attenuationDistance" in far and ("transmissionTexture" in e.get("KHR_materials_transmission", {}) or said.get("glass")):
        said["depth"] = far["attenuationDistance"]
        tint = _shade(far.get("attenuationColor", (1, 1, 1)))
        if "baseColorTexture" in q:
            said["inside"] = tint
        if np.min(said.get("color", 1)) >= (255 if np.ndim(said.get("color")) == 3 else 1):
            said.pop("inside", None)
            said["color"] = tint
    # ---- as it came: for what has no word of its own, and for what nobody changes
    def held(x):
        """Its words, and in the place of a picture's number whose picture it is: one of the look's own, or its bytes."""
        if isinstance(x, list):
            return [held(y) for y in x]
        if not isinstance(x, dict):
            return x
        o = {k: held(y) for k, y in x.items()}
        for k in ("index", "texture"):
            if isinstance(x.get(k), int) and (k == "index" or "library" in x):
                n = raw({"index": x[k]})
                o[k] = next((slot for slot, t in (("normalTexture", m.get("normalTexture")), ("baseColorTexture", q.get("baseColorTexture")), ("metallicRoughnessTexture", both)) if t and raw(t) == n), n)
                if isinstance(o[k], int):
                    pics[n] = raw({"index": x[k]}, True)
        return o
    pics, more = {}, []
    for k, x in e.items():
        if strips and k in _HAIR:
            continue
        odd = set(x) - _WORN.get(k, ((), set()))[1] if isinstance(x, dict) and k in _WORN else {k}
        more += [k.replace("KHR_materials_", "") if k not in _WORN else y for y in sorted(odd)]
    more += sorted({k for k in set(m) - {"name", "pbrMetallicRoughness", "extensions", "extras", "normalTexture", "occlusionTexture", "emissiveTexture", "emissiveFactor", "alphaMode", "alphaCutoff", "doubleSided"}}
                   | {k for k in set(q) - {"baseColorFactor", "baseColorTexture", "metallicFactor", "roughnessFactor", "metallicRoughnessTexture"}})
    came = {k: held(x) for k, x in m.items() if k not in ("name", "normalTexture", "occlusionTexture", "emissiveTexture")}
    said["came"] = _Came({"is": came, "pics": pics, "more": more, "wraps": wraps, "said": dict(said)})
    return said


def _same(a, b):
    return a is b or (np.ndim(a) < 2 and np.ndim(b) < 2 and a is not None and b is not None and np.shape(a) == np.shape(b) and bool(np.all(np.asarray(a) == np.asarray(b))))


def _put_back(path, looks):
    """Into a .glb that was just written, what its materials had in the file they came from and a look does not say, and as it was what nobody changed."""
    looks = {n: x for n, x in looks.items() if isinstance(x.get("came"), _Came)}
    if not looks:
        return
    j, d, _ = _opened(path)
    was, new, put = json.dumps(j), {}, {}
    for w in j.get("materials", ()):
        look = looks.get(w.get("name"))
        if look is None:
            continue
        came, said = look["came"], look["came"]["said"]
        m, stays = came["is"], lambda *keys: all(_same(look.get(k), said.get(k)) for k in keys)          # noqa: E731
        slots = {"normalTexture": w.get("normalTexture"), **{k: w.get("pbrMetallicRoughness", {}).get(k) for k in ("baseColorTexture", "metallicRoughnessTexture")}}

        def back(x):
            """What was held, its pictures in this file; None for what stood on a picture that is no more."""
            if isinstance(x, list):
                return [back(y) for y in x]
            if not isinstance(x, dict):
                return x
            o = {}
            for k, y in x.items():
                if k == "index" or k == "texture" and "library" in x:
                    if isinstance(y, str):
                        if not slots.get(y):
                            return None
                        o[k] = slots[y]["index"]
                        continue
                    if y not in came["pics"]:
                        return None
                    b = came["pics"][y]
                    if b not in put:
                        new[len(j["bufferViews"])] = b
                        j["bufferViews"].append({"buffer": 0, "byteOffset": 0, "byteLength": 0})
                        j.setdefault("images", []).append({"bufferView": len(j["bufferViews"]) - 1, "mimeType": "image/jpeg" if b[:2] == b"\xff\xd8" else "image/webp" if b[:4] == b"RIFF" else "image/png"})
                        j.setdefault("textures", []).append({"source": len(j["images"]) - 1})
                        put[b] = len(j["textures"]) - 1
                    o[k] = put[b]
                elif (y := back(y)) is not None:
                    o[k] = y
            return o

        def as_was(at, of, key):
            if key in of:
                at[key] = back(of[key])
            else:
                at.pop(key, None)
        e, had = w.setdefault("extensions", {}), m.get("extensions", {})
        for k in {**dict.fromkeys(_WORN), **had}:
            if look.get("strips") and k in _HAIR and (k in e or k not in had) or k == "KHR_materials_transmission" and np.ndim(look.get("glass")) >= 2:
                continue
            if k not in _WORN:
                if (x := back(had[k])) is not None:
                    e[k] = x
            elif stays(*_WORN[k][0]):
                as_was(e, had, k)
            elif k in e and k in had:                       # changed in what has a word; the rest of it, a picture of where it is, is still its own
                e[k] = {**{y: z for y, z in back(had[k]).items() if y not in _WORN[k][1]}, **e[k]}
        if not e:
            del w["extensions"]
        if stays("cut", "sheer", "color", "glow"):
            as_was(w, m, "alphaMode")
            as_was(w, m, "alphaCutoff")
        if stays("two_sided"):
            as_was(w, m, "doubleSided")
        q, p = m.get("pbrMetallicRoughness", {}), w.get("pbrMetallicRoughness", {})
        if "baseColorTexture" not in p and stays("color", "sheer", "glass", "depth") and "baseColorFactor" in q:
            p["baseColorFactor"] = q["baseColorFactor"]
        if "metallicRoughnessTexture" not in p and "metallicRoughnessTexture" not in q and stays("rough", "metal"):
            for k in ("roughnessFactor", "metallicFactor"):
                as_was(p, q, k)
            if "rough" not in said and not {*p} - {"baseColorFactor"} and p.get("baseColorFactor", [1, 1, 1, 1]) == [1, 1, 1, 1]:
                w.pop("pbrMetallicRoughness", None)
        if "emissiveTexture" not in w and "emissiveFactor" in m and "emissiveTexture" not in came["wraps"] and stays("glow"):
            w["emissiveFactor"] = m["emissiveFactor"]
        for at, of in ((w, m), (p, q)):
            for k in came["more"]:
                if k in of and k not in at and (x := back(of[k])) is not None:
                    at[k] = x
        extras = m.get("extras")
        if isinstance(extras, dict):
            x = w.setdefault("extras", {})
            for k, y in extras.items():
                if k != "relay" and k not in x and (y := back(y)) is not None:
                    x[k] = y
            if isinstance(extras.get("relay"), dict):
                own = x.setdefault("relay", {})
                for k, y in extras["relay"].items():
                    if k not in own and k not in ("strips", "tint") and (k not in ("soft", "soft_on", "under", "sheer") or stays("soft", "sheer")) and (k != "under" or stays("color")):
                        own[k] = y
        elif extras is not None:
            w["extras"] = extras
        for slot, wrap in came["wraps"].items():
            at = p if slot in ("baseColorTexture", "metallicRoughnessTexture") else w
            if wrap and slot in at and stays(*{"baseColorTexture": ("color",), "normalTexture": ("normal",), "emissiveTexture": ("glow",), "occlusionTexture": ("ao",)}.get(slot, ("rough", "metal"))):
                if wrap not in (of := j.setdefault("samplers", [])):
                    of.append(wrap)
                t = {**j["textures"][at[slot]["index"]], "sampler": of.index(wrap)}
                if t not in j["textures"]:
                    j["textures"].append(t)
                at[slot]["index"] = j["textures"].index(t)
    used = sorted({k for at, _ in _spelled({k: x for k, x in j.items() if k not in ("accessors", "bufferViews")}) for k in re.findall(r"extensions/([^/]+)", at)})
    if used:
        j["extensionsUsed"] = used
    else:
        j.pop("extensionsUsed", None)
    if json.dumps(j) != was:
        _repacked(path, j, d, new, True)


def read(path):
    """A .glb as a Mesh at rest, with its bones, clips, shapes and looks: what write() takes as mats, its pictures among them. .hulls: what it is collided with, meshes; .sockets: {"grip": (x, y, z) or ((x, y, z), turn
    in degrees)}; write() puts both into the file again. What of it no mesh has is told. Any other file: ra.solid.file(path)."""
    return _read(path)


def _read(path, aloud=True):
    try:
        with open(_real(path), "rb") as f:
            b = f.read()
    except (OSError, TypeError) as e:
        raise Wrong(f"read: {path!r} is no file that can be opened ({getattr(e, 'strerror', None) or 'it is no name'})", None if isinstance(e, TypeError) else f"its name from {os.path.abspath(root or '.')}, or all of it from /") from None
    if b[:4] != b"glTF":
        raise Wrong(f"{path} is no .glb", "ra.solid.file(path) reads .gltf, .fbx, .obj, .ply, .stl and .npz")
    try:
        return _came_in(path, b, aloud)
    except (KeyError, IndexError, TypeError, ValueError, struct.error, UnicodeDecodeError) as e:
        if isinstance(e, Wrong):
            raise
        raise Wrong(f"{path} is no whole .glb: {type(e).__name__} {e}") from e


def _came_in(path, b, aloud):
    n = int.from_bytes(b[12:16], "little")
    j, at = json.loads(b[20:20 + n]), 28 + n
    if packed := [x for x in j.get("extensionsRequired", ()) if x in ("KHR_draco_mesh_compression", "EXT_meshopt_compression", "KHR_texture_basisu")]:
        raise Wrong(f"{path} is packed ({', '.join(packed)}), and that is not read here", "saved once more without, by whatever made it")
    lost, kept = [], []

    def part(i):
        w = j["bufferViews"][i]
        return b[at + w.get("byteOffset", 0):at + w.get("byteOffset", 0) + w["byteLength"]], w.get("byteStride")

    def numbers(i):
        a = j["accessors"][i]
        if "sparse" in a:
            few, o = a["sparse"], flat({k: x for k, x in a.items() if k != "sparse"})
            o = o if o.dtype.kind == "f" or not a.get("normalized") else o.astype(np.float32)
            at_ = flat({"count": few["count"], "type": "SCALAR", **few["indices"]})
            o[at_.reshape(-1).astype(np.int64)] = flat({"count": few["count"], "type": a["type"], "componentType": a["componentType"], "normalized": a.get("normalized", False), **few["values"]})
            return o
        return flat(a)

    def flat(a):
        t, wide = np.dtype(_NUMS[a["componentType"]]), _WIDE[a["type"]]
        if "bufferView" not in a:
            return np.zeros((a["count"], wide), np.float32 if a.get("normalized") else t)
        (p, step), from_ = part(a["bufferView"]), a.get("byteOffset", 0)
        step = step or t.itemsize * wide
        if not a["count"]:
            return np.zeros((0, wide), t)
        long = (a["count"] - 1) * step + t.itemsize * wide
        if from_ + long > len(p):
            raise ValueError("numbers past its end")
        rows = np.ndarray((a["count"], wide), t, p, from_, (step, t.itemsize))
        return np.maximum(rows / np.float32(np.iinfo(t).max), -1) if a.get("normalized") else rows.copy()

    def raw(of, whole=False):
        """Which picture that is, or its bytes."""
        t = j["textures"][of["index"]]
        i = t["source"] if "source" in t else t["extensions"]["EXT_texture_webp"]["source"]
        if not whole:
            return i
        i = j["images"][i]
        if "bufferView" in i:
            return bytes(part(i["bufferView"])[0])
        if i["uri"].startswith("data:"):
            return base64.b64decode(i["uri"].split(",", 1)[1])
        beside = os.path.join(os.path.dirname(_real(path)), urllib.parse.unquote(i["uri"]))
        try:
            with open(beside, "rb") as f:
                return f.read()
        except OSError:
            raise Wrong(f"{path}: its picture {i['uri']} is a file of its own, and not there", f"put it at {beside}") from None
    seen_ = {}

    def image(of, rough=False):
        i = raw(of)
        if i not in seen_:
            p = raw(of, True)
            seen_[i] = x = _unpacked(p)
            if p[:2] == b"\xff\xd8":
                _keep_came(p, x, rough)
        return seen_[i]
    nodes, up = j.get("nodes", []), {}
    for i, x in enumerate(nodes):
        up.update((k, i) for k in x.get("children", []))

    def own(i):
        x, m = nodes[i], np.eye(4)
        if "matrix" in x:
            return _f64(x["matrix"]).reshape(4, 4).T
        q = _f64(x.get("rotation", (0, 0, 0, 1)))
        m = _matrix(q / max(np.linalg.norm(q), 1e-12), x.get("translation", (0, 0, 0)))
        m[:3, :3] = m[:3, :3] * _f64(x.get("scale", (1, 1, 1)))
        return m

    def stands(i):
        """Where a node stands in the model, 4 by 4."""
        o = np.eye(4)
        while i is not None:
            o, i = own(i) @ o, up.get(i)
        return o
    called = lambda i: nodes[i].get("name", "")          # noqa: E731
    hull = [i for i, x in enumerate(nodes) if "mesh" in x and (called(i).startswith(_SOLID) or called(i).endswith(("-colonly", "-convcolonly")))]
    seen = [i for i, x in enumerate(nodes) if "mesh" in x and i not in hull]
    grips = [i for i, x in enumerate(nodes) if "mesh" not in x and called(i).startswith("SOCKET_")]
    if not seen:
        raise Wrong(f"{path} has no mesh")
    # ---- bones: those of every skin, and what moves them from above
    bones = list(dict.fromkeys(k for i in seen if "skin" in nodes[i] for k in j["skins"][nodes[i]["skin"]]["joints"]))

    def over(k, among):
        """The next of those that it hangs on, or None."""
        k = up.get(k)
        while k is not None and k not in among:
            k = up.get(k)
        return k
    if bones:
        above = {k for i in bones for k in _above(up, i)} - set(bones)
        for a in j.get("animations", []):
            for c in a.get("channels", []):
                k = c["target"].get("node")
                if k in above and c["target"]["path"] in ("rotation", "translation") and k not in bones:
                    x = numbers(a["samplers"][c["sampler"]]["output"])
                    if np.ptp(x, axis=0).max() > 1e-6:
                        bones.append(k)
        bones += [i for i in grips if over(i, set(bones)) is not None]
        grips = [i for i in grips if i not in bones]
    depth = {k: len(_above(up, k)) for k in bones}
    order = bones if all((o := over(k, set(bones))) is None or bones.index(o) < i for i, k in enumerate(bones)) else sorted(bones, key=lambda k: depth[k])
    place = {k: i for i, k in enumerate(order)}
    # ---- materials: each a name of its own
    mats, names = [*j.get("materials", [])], []
    if not mats or any("material" not in p for i in seen for p in j["meshes"][nodes[i]["mesh"]]["primitives"]):
        mats.append({})
    for m in mats:
        name, k = m.get("name") or "Body", 2
        while name in names:
            name, k = f"{m.get('name') or 'Body'}_{k}", k + 1
        names.append(name)
    # Of several uv a triangle has the one its pictures lie by.
    lies = []
    for m, name in zip(mats, names):
        q = m.get("pbrMetallicRoughness", {})
        infos = [x for x in (q.get("baseColorTexture"), m.get("normalTexture"), q.get("metallicRoughnessTexture"), m.get("occlusionTexture"), m.get("emissiveTexture"), m.get("extensions", {}).get("KHR_materials_transmission", {}).get("transmissionTexture")) if x]
        by = [((t := x.get("extensions", {}).get("KHR_texture_transform", {})).get("texCoord", x.get("texCoord", 0)), (*t.get("offset", (0, 0)), t.get("rotation", 0), *t.get("scale", (1, 1)))) for x in infos]
        if len(set(by)) > 1:
            lost.append(f"that the pictures of {name} lie by {'several uv' if len({x for x, _ in by}) > 1 else 'uv turned or scaled each in its own way'} (all lie by its first here)")
        lies.append(by[0] if by else (0, (0, 0, 0, 1, 1)))
    v, f, uv, nn, c, mat, held, goes, many, dyed, still, outside, ways = [], [], [], [], [], [], [], {}, 0, set(), {}, set(), 0
    for i in seen:
        node, of = nodes[i], stands(i)
        mesh = j["meshes"][node["mesh"]]
        if "skin" in node:
            skin = j["skins"][node["skin"]]
            to = np.array([place[k] for k in skin["joints"]])
            back = numbers(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1) if "inverseBindMatrices" in skin else np.eye(4)[None]
            by = np.stack([stands(k) for k in skin["joints"]]) @ back
        elif bones:
            hangs = i if i in place else over(i, place)
            if hangs is None:
                lost.append(f"that {called(i) or mesh.get('name', 'a part')} hangs on no bone (it goes with {nodes[order[0]].get('name', 'the first')} here)")
        for p in mesh["primitives"]:
            a = p["attributes"]
            if p.get("mode", 4) != 4:
                raise Wrong(f"{path}: a part of it is no plain triangles", "ra.solid.file(path)")
            x = numbers(a["POSITION"]).astype(np.float64)
            k = numbers(p["indices"]).astype(np.int64).reshape(-1, 3) if "indices" in p else np.arange(len(x)).reshape(-1, 3)
            if not len(k):
                continue
            if "skin" in node:
                g, w = (np.concatenate([numbers(a[f"{x}_{i}"]) for i in range(8) if f"{x}_{i}" in a], 1) for x in ("JOINTS", "WEIGHTS"))
                g, w = _most(g.astype(np.int64), w.astype(np.float64)) if g.shape[1] > 4 else (g.astype(np.int64), w.astype(np.float64) / np.maximum(w.sum(1, keepdims=True), 1e-9))
                m = np.einsum("nk,nkij->nij", w, by[g])
                held.append(np.c_[to[g], w])
            else:
                m = np.broadcast_to(of, (len(x), 4, 4))
                if bones:
                    held.append(np.tile([place[hangs] if hangs is not None else 0, 0, 0, 0, 1, 0, 0, 0], (len(x), 1)))
            flips = np.linalg.det(m[0, :3, :3]) < 0
            y = np.einsum("nij,nj->ni", np.linalg.inv(m[:, :3, :3]).transpose(0, 2, 1), numbers(a["NORMAL"]).astype(np.float64)) if "NORMAL" in a else None
            x = np.einsum("nij,nj->ni", m[:, :3, :3], x) + m[:, :3, 3]
            k = k[:, ::-1] if flips else k
            v.append(np.c_[x[:, 0], -x[:, 2], x[:, 1]].astype(np.float32))
            f.append(k + many)
            for t, name in zip(p.get("targets", []), _shape_names(mesh, p)):
                if "POSITION" in t:
                    q = np.einsum("nij,nj->ni", m[:, :3, :3], numbers(t["POSITION"]))
                    goes.setdefault(name, []).append((many, np.c_[q[:, 0], -q[:, 2], q[:, 1]].astype(np.float32)))
            many += len(x)
            stuff = p.get("material", len(mats) - 1)
            mat.append(np.full(len(k), stuff))
            of_, (dx, dy, turn, sx, sy) = lies[stuff]
            at_ = f"TEXCOORD_{of_}" if f"TEXCOORD_{of_}" in a else "TEXCOORD_0"
            if at_ in a:
                q = numbers(a[at_]).astype(np.float32)
                if (dx, dy, turn, sx, sy) != (0, 0, 0, 1, 1):
                    q = _f64(q) * (sx, sy)
                    q = np.stack([q[:, 0] * np.cos(turn) + q[:, 1] * np.sin(turn) + dx, q[:, 1] * np.cos(turn) - q[:, 0] * np.sin(turn) + dy], 1).astype(np.float32)
                if q.min() < -1e-3 or q.max() > 1.001:
                    outside.add(stuff)
                uv.append(q[k])
            else:
                uv.append(None)
            hue = numbers(a["COLOR_0"]).astype(np.float32) if "COLOR_0" in a else None
            c.append(np.ones((len(x), 3), np.float32) if hue is None else hue[:, :3])
            if hue is not None and hue[:, :3].min() < 1:
                dyed.add(stuff)
            if hue is not None and hue.shape[1] == 4 and hue[:, 3].min() < .999:
                still["how far its points are seen through (COLOR_0)"] = 1
            ours = (mats[stuff].get("extras") or {}).get("relay") if isinstance(mats[stuff].get("extras"), dict) else None
            for n_, i_ in a.items():
                if n_.startswith("TEXCOORD_") and isinstance(ours, dict) and ours.get("strips"):
                    continue                        # ours, of hair: write() works it out again
                if n_ not in ("POSITION", "NORMAL", "TANGENT", "COLOR_0", at_) and not n_.startswith(("JOINTS_", "WEIGHTS_")):
                    q = numbers(i_)
                    # One that says nothing, or the same again, is no loss.
                    if np.ptp(q, axis=0).max(initial=0) > 1e-6 and not (n_.startswith("TEXCOORD_") and at_ in a and np.allclose(q, numbers(a[at_]), atol=1e-5)):
                        still[{"TEXCOORD": "another uv", "COLOR": "more colours by point"}.get(n_.rsplit("_", 1)[0], "numbers by point") + f" ({n_})"] = 1
            nn.append(None if y is None else (np.stack([y[:, 0], -y[:, 2], y[:, 1]], -1) / np.maximum(np.linalg.norm(y, axis=1, keepdims=True), 1e-30))[k].astype(np.float32))
            bare = np.ones((len(k), 3), bool) if y is None else ~(np.abs(nn[-1]).max(2) > .1)
            if bare.any():                          # a corner without a way, or with one that is no number: that of its triangle
                q = np.cross(v[-1][k[:, 1]] - v[-1][k[:, 0]], v[-1][k[:, 2]] - v[-1][k[:, 0]]).astype(np.float64)
                long = np.linalg.norm(q, axis=1, keepdims=True)
                q = np.where(long > 0, q / np.maximum(long, 1e-30), (0, 0, 1)).astype(np.float32)
                if y is None:
                    nn[-1] = np.repeat(q[:, None], 3, 1)
                else:
                    nn[-1][bare] = np.broadcast_to(q[:, None], nn[-1].shape)[bare]
            ways += y is not None
        if any(node.get("weights", mesh.get("weights", ()))):
            still["how far its shapes are on at rest"] = 1
    if not v:
        raise Wrong(f"{path} has no mesh")
    v, f = np.concatenate(v), np.concatenate(f)
    # One point where corners meet, but not of what is held or coloured otherwise there.
    shades = np.concatenate(c) if dyed else None
    held = np.concatenate(held) if bones else None
    far = {}
    for name, l in goes.items():
        far[name] = np.zeros_like(v)
        for i, x in l:
            far[name][i:i + len(x)] = x
    apart = np.round(np.concatenate(list(far.values()), 1) @ np.random.default_rng(1).random((3 * len(far), 1)) * 1e5).astype(np.float32) if far else None      # nor of what goes elsewhere
    _, one, to = np.unique(np.concatenate([x for x in (v, shades, held, apart) if x is not None], 1), axis=0, return_index=True, return_inverse=True)
    f = to.reshape(-1)[f]
    o = Mesh(v[one], f, n=np.concatenate(nn) if ways else None, c=None if shades is None else _screen(shades[one]), mat=np.concatenate(mat), mats=names, _sure=True)
    for name, x in far.items():
        if not (name.endswith("_mid") and name[:-4] in far):
            o.shapes[name] = np.stack([x[one] / 2 + (far[name + "_mid"][one] if name + "_mid" in far else 0), x[one]]).astype(np.float32)
    clips = j.get("animations", [])
    if bones:
        g = [stands(k) for k in order]
        turn = [_turn(m[:3, :3] / np.maximum(np.linalg.norm(m[:3, :3], axis=0), 1e-30)) for m in g]
        called_ = []
        for k in order:
            name, n_ = nodes[k].get("name") or f"bone_{k}", 2
            while name in called_:
                name, n_ = f"{nodes[k].get('name') or f'bone_{k}'}_{n_}", n_ + 1
            called_.append(name)
        o.bones = Bones(called_, [place.get(over(k, place), -1) for k in order], [(m[0, 3], -m[2, 3], m[1, 3]) for m in g], [(x, -z, y, w) for x, y, z, w in turn])
        o.joints, o.weights = held[one, :4].astype(np.int64), held[one, 4:].astype(np.float32)
        named = {i: _shape_names(j["meshes"][nodes[i]["mesh"]]) for i in seen if any("targets" in p for p in j["meshes"][nodes[i]["mesh"]]["primitives"])}
        from_ = {k: stands(up[k]) if k in up else np.eye(4) for k in order}
        for i, a in enumerate(clips):
            name, n_ = a.get("name") or f"clip{i}", 2
            while name in o.clips:
                name, n_ = f"{a.get('name') or f'clip{i}'}_{n_}", n_ + 1
            x = _moved(a, o.bones, place, numbers, named, from_, lambda k: nodes[k].get("scale", (1, 1, 1)), lambda says: still.setdefault(f"{says} in {name}", 1))
            if x:
                o.clips[name] = x
    elif clips:
        still[f"{len(clips)} clip{'s' if len(clips) > 1 else ''}: what moves there is no bone"] = 1
    if all(x is not None for x in uv):
        o.uv = np.concatenate(uv) * np.float32([1, -1]) + np.float32([0, 1])
    elif any(x is not None for x in uv):
        # What has none lies in one place.
        o.uv = np.concatenate([np.zeros((len(x), 3, 2), np.float32) if y is None else y * np.float32([1, -1]) + np.float32([0, 1]) for x, y in zip(mat, uv)])
    o.looks = {}
    for k, (m, name) in enumerate(zip(mats, names)):
        if k == len(j.get("materials", [])):
            continue                # of what has no material nothing is known
        q, wraps = m.get("pbrMetallicRoughness", {}), {}
        for slot, t in (("baseColorTexture", q.get("baseColorTexture")), ("metallicRoughnessTexture", q.get("metallicRoughnessTexture")), *((x, m.get(x)) for x in ("normalTexture", "occlusionTexture", "emissiveTexture"))):
            if t:
                s = j["samplers"][j["textures"][t["index"]]["sampler"]] if "sampler" in j["textures"][t["index"]] else {}
                # How a picture goes on past its edge is asked only where uv go there; and dots that stay dots.
                wraps[slot] = {x: y for x, y in s.items() if x.startswith("wrap") and y != 10497 and k in outside or x.endswith("Filter") and y in (9728, 9984, 9986)}
        o.looks[name] = said = _look(m, image, raw, wraps)
        said["came"]["dyed"] = k in dyed
        if said["came"]["more"]:
            kept.append(f"{', '.join(said['came']['more'])} of {name}")
    # ---- what it is collided with, and its named places
    for i in hull:
        of = stands(i)
        for p in j["meshes"][nodes[i]["mesh"]]["primitives"]:
            x = numbers(p["attributes"]["POSITION"]) @ of[:3, :3].T + of[:3, 3]
            k = numbers(p["indices"]).astype(np.int64).reshape(-1, 3) if "indices" in p else np.arange(len(x)).reshape(-1, 3)
            x, to = np.unique(np.c_[x[:, 0], -x[:, 2], x[:, 1]].astype(np.float32), axis=0, return_inverse=True)
            if len(k):
                o.hulls.append(Mesh(x, to.reshape(-1)[k[:, ::-1] if np.linalg.det(of[:3, :3]) < 0 else k], mat="Collision", _sure=True))
    for i in grips:
        of = stands(i)
        at_, r = of[[0, 2, 1], 3] * (1, -1, 1), of[:3, :3] / np.maximum(np.linalg.norm(of[:3, :3], axis=0), 1e-30)
        r = (r[[0, 2, 1]] * [[1], [-1], [1]])[:, [0, 2, 1]] * (1, -1, 1)
        at_, r = (tuple(round(float(x), d) + 0. for x in y) for y, d in ((at_, 6), (_degrees(r), 4)))
        o.sockets[called(i)[7:]] = (at_, r) if any(r) else at_
    for p in sorted({p for p, _ in _spelled(j)}):
        if not any(t.match(p) for t in _TAKEN):
            p = p.replace("/[]", "")
            still[{"cameras": "its cameras", "nodes/camera": "its cameras"}.get("/".join(p.split("/")[:2]) if p.startswith("nodes") else p.split("/")[0], "its lights" if "KHR_lights_punctual" in p else "/".join(p.split("/")[:3]))] = 1
    if aloud:
        if lost or still:
            o.told = _shown({"wrong": [f"{path}: read() leaves out {'; '.join([*still, *lost][:6])}"]})
        if kept:
            x = f"{path}: {'; '.join(kept[:4])}{' ..' if len(kept) > 4 else ''}: no word of a look says that, and write() puts it back as it came"
            _shown({"wrong": [x]})
            o.told["notes"] = [x]
    return o


def _above(up, k):
    """All that a node hangs on."""
    o = []
    while (k := up.get(k)) is not None and len(o) <= len(up):
        o.append(k)
    return o


def _shape_names(mesh, p=None):
    """The names of its shapes; by number where the file has none."""
    many = max(len(x.get("targets", ())) for x in mesh["primitives"])
    names = list((mesh.get("extras") or {}).get("targetNames", ()))[:many] if isinstance(mesh.get("extras", {}), dict) else []
    return names + [f"shape_{i}" for i in range(len(names), many)]


def _degrees(r):
    """A turn as 3 by 3, as degrees about x, then y, then z."""
    y = np.arcsin(np.clip(-r[2, 0], -1, 1))
    if abs(r[2, 0]) > .9999999:
        return np.degrees([0, y, np.arctan2(-r[0, 1], r[1, 1])])
    return np.degrees([np.arctan2(r[2, 1], r[2, 2]), y, np.arctan2(r[1, 0], r[0, 0])])


class _Picture(np.ndarray):
    """An array as any other, but that a print of it is one line and not a screen of numbers."""
    def __repr__(self):
        return self._line() or repr(self.view(np.ndarray))

    def __str__(self):
        return self._line() or str(self.view(np.ndarray))

    def __array_wrap__(self, x, context=None, return_scalar=False):
        return x[()] if np.ndim(x) == 0 else np.asarray(x).view(_Picture)        # the mean of one is a number

    def _line(self):
        return self.ndim == 3 and self.size >= 3000 and f"<picture {self.shape[1]} x {self.shape[0]}, an array {self.shape} {self.dtype}, in no file: PIL's Image.fromarray(x).save('x.png')>"


def picture(path):
    """A .png, .jpg or .webp as an array, (h, w, 3 or 4) uint8."""
    x = ask("door", do="pixels", of=[path])
    try:
        with np.load(_real(x["out"])) as z:
            return z["pixels"].view(_Picture)
    finally:
        _gone([x["out"]])


# The calls a mesh and each space has, and what is meant by names they have elsewhere: the program writes them here.
_CALLS, _MEANT = {}, {}
