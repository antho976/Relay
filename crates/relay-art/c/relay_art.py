"""relay-art for your own Python: arrays in, one job, arrays back. `relay-art door relay_art.py` wrote this file; numpy is all it needs.

    import relay_art as ra
    high = ra.Mesh(v, f, c=colours, mat="Bronze")              # metres, Z up, the front to -Y; triangles anticlockwise from outside
    low  = high.fewer(tris=6000).unwrap(2048)                  # any call of a solid is one of a mesh
    maps = low.bake(high, 2048)                                # {"normal", "ao", "color"} as uint8 pictures
    low.write("SM_Bell.glb", {"Bronze": {**maps, "rough": .35, "metal": 1}}, far=[.5, .2], collide="mesh")
    low.check(); picture = low.look("3/4", near=[0, 0, 1])      # what is wrong with it is said, and stands in low.told

What is wrong with an array is a relay_art.Wrong that says which row and number.
"""
import ctypes, fnmatch, json, os, shutil, socket, struct, subprocess, sys, threading, time, types, zlib
import numpy as np

PROGRAM = "/home/anthony/.local/share/relay-art-tools/art-c-beside-1"                # which program wrote this; RELAY_ART goes before it, and the one on PATH is the last
root = None                 # the folder every path is inside; None: the current one
__all__ = ["Mesh", "Bones", "Wrong", "solid", "cloth", "forge", "world", "tex", "asset", "said", "npz", "one_skin", "surface", "seen", "noise", "cells", "strokes", "outline", "balls", "melt", "read", "ask", "picture"]


class Wrong(ValueError):
    """What cannot be done; .why, and .fix, what to do instead, where that is known."""
    def __init__(self, why, fix=None):
        super().__init__(f"{why}. Fix: {fix}" if fix else why)
        self.why, self.fix = why, fix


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

    def file(x):
        if isinstance(x, (Mesh, npz)):
            files.append(_path(".npz"))
            names[files[-1]] = ", ".join(x.mats) if isinstance(x, Mesh) else "the mesh"
            np.savez(_real(files[-1]), **(x._arrays() if isinstance(x, Mesh) else x.arrays))
            return files[-1]
        return [file(y) for y in x] if isinstance(x, (list, tuple)) else x
    options = {k: file(v) for k, v in options.items()}
    try:
        a = _asked({"op": op, "root": os.path.abspath(root or "."), **{k.rstrip("_"): _plain(v) for k, v in options.items()}})
        if files and str(a.get("out", "")).endswith(".npz"):
            with np.load(_real(a["out"])) as z:
                a["arrays"] = {k: z[k] for k in z.files}
            files += [a["out"]] if a["out"] != options.get("out") else []
        for x in a.get("wrong") or ():
            for f, name in names.items():
                if isinstance(x, dict) and "what" in x:
                    x["what"] = x["what"].replace(f, name)
        return a
    except Wrong as e:
        why = e.why
        for i, f in enumerate(files):
            why = why.replace(f, "the mesh" if len(files) == 1 else f"mesh {i} of the ask")
        raise Wrong(why, e.fix) from None
    finally:
        _gone(files)


def _asked(o):
    try:
        a = _line(o, False)
    except (ConnectionError, FileNotFoundError):        # it rested, or a new one took its place
        a = _line(o, True)
    if not a.get("ok", True):
        e = a.get("error") or {}
        raise Wrong(e.get("message", "it was refused") if isinstance(e, dict) else str(e), e.get("fix") if isinstance(e, dict) else None)
    return a


def _plain(x):
    if isinstance(x, np.ndarray):
        return x.tolist()
    if isinstance(x, np.generic):
        return x.item()
    if isinstance(x, dict):
        return {k: _plain(v) for k, v in x.items()}
    return [_plain(v) for v in x] if isinstance(x, (list, tuple)) else x


_heard = set()


def _shown(told):
    """What is wrong with what a job made, on the screen the first time it is so; it stands in told["wrong"] every time."""
    for x in told.get("wrong", ()):
        x = f"{x['what']} (point {x['point']})" if isinstance(x, dict) else x
        if x not in _heard:
            _heard.add(x)
            print("relay_art:", x, file=sys.stderr, flush=True)
    return told


def _offs(told):
    """Where a thing leaves its photograph, in outline and in fine marks, on the screen: each line once."""
    for x in [*told.get("off", ()), *([told["marks"]] if told.get("marks") else ())]:
        if x not in _heard:
            _heard.add(x)
            print("relay_art: beside the photo:", x, file=sys.stderr, flush=True)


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


def _forgotten(stem):
    """What the program keeps of a file, cameras and versions, once that file was there for one call."""
    for d in (_real(".relay-art/look"), _real(".relay-art/snap")):
        for x in os.listdir(d) if os.path.isdir(d) else ():
            if stem + "_glb" in x:
                shutil.rmtree(os.path.join(d, x), ignore_errors=True)
                _gone([os.path.join(os.path.abspath(d), x)])


def _job(do, files, **options):
    """One job of the door: `files` are dicts of arrays. What it answers, its arrays among them."""
    names = []
    try:
        for a in files:
            names.append(_path(".npz"))
            np.savez(_real(names[-1]), **a)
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
                a["mesh"] = read(a["out"])
            else:
                with np.load(_real(a["out"])) as z:
                    a["arrays"] = {k: z[k] for k in z.files}
        return a
    finally:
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
    return _made(a, parts, held, mat, keep, whole)


def _made(a, parts, held, mat, keep, whole):
    g = a["arrays"]
    o = Mesh(g["v"], g["f"], mat=g["mat"].reshape(-1).astype(np.int64), mats=a.get("mats", ["Body"]), _sure=True)
    flat = parts and isinstance(parts[0], str) and parts[0].startswith("cloth.")
    if "uv" in g and (flat or whole or (keep and held and (all(m.uv is not None for m in held) or any(np.ndim(x) > 1 for m in held for l in m.looks.values() for x in l.values())))):
        o.uv = g["uv"]
    if a.get("wrong"):
        o.told = _shown({"wrong": a["wrong"]})
    if keep and held:
        o._from(held, g["from"].reshape(-1), g["pfrom"].reshape(-1), g["pshare"], mat)
    return o


class _Space:
    def __init__(self, name, how):
        self._n, self._how = name, how

    def __getattr__(self, call):
        if call.startswith("_"):
            raise AttributeError(call)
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
        return lambda *a, **k: _Edit(*self._p, "." + name, *_args(a, k))

    def done(self, mat=None):
        return _make(self._p, mat, True, False)


def _turn_words(x):
    return x.replace("turn one side's faces over (their corners the other way round)", "m = m.outward()")


class _Seen(dict):
    """What a look, a check or a bake said: of the mesh as it was then, not of what is made of it."""


class Mesh:
    """v (n, 3), f (m, 3); by corner uv (m, 3, 2), v up, and n (m, 3, 3), or one a point; c (n, 3) colours by point or one for all, 0..1 or uint8, as a screen has them;
    mat: a name, or a number a triangle into mats. joints, weights (n, 4) and bones: what holds each point. Change the arrays as you like."""
    def __init__(self, v, f, uv=None, n=None, c=None, mat="Body", mats=None, bones=None, joints=None, weights=None, _sure=False):
        self.v, self.f = np.asarray(v), np.asarray(f)
        self.uv, self.n, self.c = (None if x is None else np.asarray(x) for x in (uv, n, c))
        if self.c is not None and self.c.shape in ((3,), (4,)):
            self.c = np.tile(self.c, (len(self.v), 1))
        self.mats = [mat] if isinstance(mat, str) else list(mats or [])
        self.mat = np.zeros(len(self.f), np.int64) if isinstance(mat, str) else np.asarray(mat)
        self.bones, self.joints, self.weights = bones, joints, weights
        self.looks = {}     # what its materials are, as mats of write(): of what brings its own along, such as strands
        self.told = {}      # what was said of the last job that made this
        self.hairs = []     # real hairs, of strands(real=True): each {"hair_at": (points, 3) metres, "hair_many": points of each, "hair_wide", "hair_color" (linear), "said"}
        if not _sure:
            self.right()

    def right(self):
        """Raises Wrong at the first array that cannot be: which, where, what number. Every job asks it."""
        # What was put there by hand may be lists, or one colour for all.
        for name in ("v", "f", "uv", "n", "c"):
            x = getattr(self, name)
            if x is not None and not isinstance(x, np.ndarray):
                setattr(self, name, np.asarray(x))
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
        self.mat = np.asarray(self.mat)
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

    def copy(self, **new):
        o = type(self).__new__(type(self))
        o.__dict__ = {k: x.copy() if isinstance(x, np.ndarray) else list(x) if isinstance(x, list) else x for k, x in self.__dict__.items()}
        # What was said when it was made is so of a copy too, unless its triangles or their places in the picture are others now.
        o.told = {} if isinstance(self.told, _Seen) or {"f", "uv"} & set(new) else dict(self.told)
        o.__dict__.update(new)
        return o

    def __add__(self, other):
        """Both in one mesh, as they lie: nothing is cut or welded, so open sheets go too. Where one has uv, n or c the other gets its own: 0, by its form, white."""
        if not isinstance(other, Mesh):
            return NotImplemented
        two = [self.right(), other.right()]
        boned = [m for m in two if m.bones is not None]
        if len(boned) == 1:
            raise Wrong("one of them has bones and the other has none", "body + other.hung(body): its loose pieces each go with the skin under them; whole=False for clothes")
        if boned and boned[0].bones.names != boned[1].bones.names:
            raise Wrong("each of them has other bones", "one.hung(other) gives it those of the other")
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
            o.bones = self.bones
            o.joints, o.weights = (np.concatenate([np.pad(np.asarray(x), ((0, 0), (0, wide - np.shape(x)[1]))) for x in y]) for y in ([m.joints for m in two], [m.weights for m in two]))
        o.looks = {**other.looks, **self.looks}
        wrong = [x for m in two if not isinstance(m.told, _Seen) for x in m.told.get("wrong", ())]
        if wrong:
            o.told = {"wrong": wrong}
        o.hairs = self.hairs + other.hairs
        return o

    def hung(self, on, whole=True, _strips=False):
        """A copy with the bones of `on`, a body that has some: each loose piece goes as one with the skin nearest to it (eyes, buckles, hair); whole=False: each
        point with the skin nearest to it (clothes)."""
        if on.bones is None:
            raise Wrong("hung(on=) is a mesh with bones, and this one has none", "body = body.rig() or .hold(bones) first")
        g = _job("hung", [on._arrays(), self._arrays()], whole=bool(whole), strips=_strips)["arrays"]
        c = np.asarray(on.f)[g["tri"].reshape(-1)]
        o = self.copy(bones=on.bones)
        o.joints, o.weights = _most(np.asarray(on.joints)[c].reshape(len(c), -1), (np.asarray(on.weights)[c] * g["share"][..., None]).reshape(len(c), -1))
        return o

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

    def _shades(self):
        c = self.c[:, :3]
        return c if c.dtype == np.uint8 else np.clip(c * 255 + .5 if c.dtype.kind == "f" else c, 0, 255).astype(np.uint8)

    def _from(self, held, faces, points, share, mat):
        """What the meshes this was made of had, by the triangle each of its own came of."""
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
        if held[0].bones is not None:
            # Of the first mesh alone: another's points go with its nearest.
            one = held[0]
            own = points < at[1]
            j, w = np.zeros((len(points), 12), np.int64), np.zeros((len(points), 12), np.float32)
            k = np.where(own[:, None], corners, 0)
            j[:], w[:] = np.asarray(one.joints)[k].reshape(-1, 12), (np.asarray(one.weights)[k] * share[..., None]).reshape(-1, 12)
            if not own.all():
                raise Wrong("a mesh with bones was joined with one that has none", "put them together first, then ask for bones")
            self.joints, self.weights = _most(j, w)
            self.bones = one.bones

    def carried(self, x):
        """Numbers at the points of the mesh this was made of (of several: one after another), at the points of this one."""
        corners, share = self.whence
        x = np.asarray(x)
        return np.einsum("nk,nk...->n...", share, x[corners])

    def edit(self):
        """Its faces and edges, chosen and changed one call after another, as spec("edit") has them; .done() makes the mesh: m.edit().extrude("top", by=.1, name="neck").bevel("neck.rim", .004).done()"""
        return _Edit(self, ".edit()")

    def __getattr__(self, name):
        # Every call a solid has in a recipe is one of a mesh, with mat= for the name of what comes of it: spec("solids"), spec("modelling"), spec("sculpt").
        if name.startswith("_") or name == "whence":
            raise AttributeError(name)

        def run(*a, **k):
            mat = k.pop("mat", None)
            return _make([self, "." + name, *_args(a, k)], mat, True, False)
        run.__name__ = name
        return run

    def drawn_to(self, *photos, far=None, fine=None):
        """A copy bent until its outline is the one these photographs have, by the names match keeps their cameras under: m.drawn_to("1", "side"). What is finer than the
        bend stays. far: metres that an outline may be off to be taken, a 16th of its size as a rule; fine: the smallest bend, a 10th (finer takes in the outline's own noise, as lumps). .told says how far off it was and is."""
        r = _job("drawn", [self._arrays("mat")], photos=[str(p) for p in photos], far=far, fine=fine)
        o = self.copy(v=r["arrays"]["v"], n=None)
        o.told = _shown({k: r[k] for k in ("off", "wrong") if k in r})
        return o

    def on_photo(self, photo, p):
        """Where places p (.., 3) of this mesh, such as maps["p"] of a bake, are on a photograph whose camera match keeps: (.., 3), its pixels across and down, and how squarely
        it sees them there, 1 straight on, 0 hidden. What you draw on the photo goes onto the texture by it: o = low.on_photo("1", maps["p"]); see = o[..., 2] > .3;
        mask[see] = drawn[o[see][:, 1].astype(int), o[see][:, 0].astype(int)]."""
        p = np.asarray(p, np.float32)
        return _job("onto", [{**self._arrays("mat"), "p": p.reshape(-1, 3)}], photos=[str(photo)])["arrays"]["xy"].reshape(p.shape)

    def smooth(self, size):
        """A copy whose form is rounded off where it is finer than so many metres, and as large as it was; the rest of it stays."""
        if not (np.ndim(size) == 0 and 0 < size < np.inf):
            raise Wrong(f"smooth({size!r}): how fine a form goes is in metres, over 0", "smooth(.01) takes off what is finer than a centimetre")
        v, f = self.v.astype(np.float64), self.f
        _, one, to = np.unique(v, axis=0, return_index=True, return_inverse=True)      # one point where corners meet
        to = to.reshape(-1)
        e = to[np.concatenate([f[:, [0, 1]], f[:, [1, 2]], f[:, [2, 0]]])]
        e = np.unique(np.sort(e[e[:, 0] != e[:, 1]], 1) @ np.int64([len(one), 1]))
        a, b = e // len(one), e % len(one)
        x, many = v[one], len(one)
        long = np.median(np.linalg.norm(x[a] - x[b], axis=1))
        near = np.maximum(np.bincount(a, minlength=many) + np.bincount(b, minlength=many), 1)[:, None]
        turns = int(np.clip(np.ceil(7 * (size / (2 * np.pi * long)) ** 2), 1, 600))

        def calm(x):
            for _ in range(turns):
                x = x + .7 * (np.stack([np.bincount(a, x[b, k], many) + np.bincount(b, x[a, k], many) for k in range(3)], 1) / near - x)
            return x
        # What the large form lost is given back.
        soft = calm(x)
        x = soft + calm(x - soft)
        return self.copy(v=x[to].astype(np.float32), n=None)

    def fewer(self, tris=None, error=None, keep=None, **k):
        """With no more than so many triangles, or no farther off than error= metres. keep=: more of them left in some places, a number a point or a triangle, 1 as usual and
        8 for eight times as many: low = m.fewer(tris=6000, keep=1 + 7 * np.exp(-(np.linalg.norm(m.v - eye, axis=1) / .03) ** 2))."""
        said_ = {n: x for n, x in (("tris", tris), ("error", error)) if x is not None}
        if keep is None and (k.keys() - {"mat"} or error is not None or tris is None or not 4 <= tris < len(self.f) or self.uv is not None or self.n is not None):
            return self.__getattr__("fewer")(**said_, **k)
        mat = k.pop("mat", None)
        if k or error is not None or tris is None:
            raise Wrong("fewer(keep=) takes tris=, how many are left, and mat=, no more" + (f": not {next(iter(k))}=" if k else ""))
        keep = None if keep is None else np.asarray(keep, np.float32).reshape(-1)
        if keep is not None and len(keep) not in (len(self.v), len(self.f)):
            raise Wrong(f"keep= has {len(keep)} numbers", f"one for each of its {len(self.v)} points, or of its {len(self.f)} triangles")
        if keep is not None and len(keep) != len(self.v):
            of, keep = keep, np.full(len(self.v), -np.inf, np.float32)      # a point has the most that a triangle at it asks
            np.maximum.at(keep, self.f.reshape(-1), np.repeat(of, 3))
            keep[np.isinf(keep) & (keep < 0)] = 1
        a = _job("fewer", [{**self._arrays("mat"), **({} if keep is None else {"keep": keep})}], tris=int(tris), mats=self.mats)
        return _made({**a, "mats": self.mats}, [self], [self], mat, True, False)

    def point_ways(self):
        """Which way the skin looks at each point, (n, 3), to move points along: m.v += m.point_ways() * heights[:, None]."""
        a, b, c = (self.v[self.f[:, k]].astype(np.float64) for k in range(3))
        n, w = np.zeros((len(self.v), 3)), np.cross(b - a, c - a)
        for k in range(3):
            for i in range(3):
                n[:, i] += np.bincount(self.f[:, k], w[:, i], len(n))
        return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-30)

    def outward(self):
        """A copy whose triangles look the way their neighbours do, each closed body outward and an open sheet as most of it did; uv, n and all else go with those turned."""
        self.right()
        many = len(self.f)
        _, to = np.unique(self.v + 0., axis=0, return_inverse=True)       # one point where corners meet; + 0.: no -0
        f = to.reshape(-1)[self.f].astype(np.int64)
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
        w = np.float64(self.v)[self.f]
        w = w - (np.stack([np.bincount(piece, w[:, :, j].mean(1), many) for j in range(3)], -1) / np.maximum(np.bincount(piece, minlength=many), 1)[:, None])[piece][:, None]
        full = np.bincount(piece, np.einsum("ij,ij->i", w[:, 0], np.cross(w[:, 1], w[:, 2])) * np.where(turn, -1, 1), many)
        is_open = np.bincount(np.tile(piece, 3), k % 2, many) > 0
        turn ^= np.where(is_open, np.bincount(piece, turn, many) * 2 > np.bincount(piece, minlength=many), full < 0)[piece]
        turn &= no[:many] != no[many:]      # a band with one side only has no outside
        o = self.copy()
        o.f = np.where(turn[:, None], self.f[:, ::-1], self.f)
        for name in ("uv", "n", "t"):
            x = self.__dict__.get(name)
            if x is not None:
                setattr(o, name, np.where(turn[:, None, None], x[:, ::-1], x))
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
        """This mesh as cloth, fallen on meshes: the same points in the same order. By point (pin= numbers of points; slack stiff weight press packed: an array, or
        one number for all), and fabric= rough=True floor= thick= .. as spec("settle") has them; told["wrong"] is where it went wrong."""
        by = {k: np.atleast_1d(np.asarray(v)) for k, v in options.items() if isinstance(v, np.ndarray) or k in ("pin", "seams", "cords", "tight", "slack", "stiff", "weight", "press", "packed", "rest", "way")}
        a = ask("settle", path=npz(**self._arrays(), **by), on=list(on), **{k: v for k, v in options.items() if k not in by})
        o = self.copy(v=a["arrays"]["v"], n=None)
        o.told = _shown({k: a[k] for k in ("wrong", "s") if k in a})
        return o

    def strap(self, through, wide=.03, deep=None, spread=None, closed=False, on=(), gap=.0005, step=None):
        """A strap or cord drawn tight on this mesh (and those of on=) between places it goes through: held at the first and the last, straight over hollows. Its line, evenly apart: p its
        underside, n the way out, along, off how far it is over the cloth, press how hard (1 / radius: times the pull in N and by wide, N/m2). By point of this mesh: into (n, 3), how far
        it is pressed in, deep= where it presses hardest, spread= beside it (v + into is the cloth under it); under 0 or 1. The strap's own form is yours: along p and n."""
        a = _job("strap", [x._arrays() for x in (self, *on)], through=np.asarray(through, float).tolist(), wide=wide, deep=deep, spread=spread, closed=closed, gap=gap, step=step)
        o = types.SimpleNamespace(**{k: x.reshape(-1) if x.shape[-1] == 1 else x.reshape(-1, 3) for k, x in a["arrays"].items()}, long=a["long"])
        return o

    def unwrap(self, size=1024, margin=None, dense=None):
        """A place in one picture for every triangle: a copy with uv, and piece, which piece of the picture each is in. dense (m,): how many times finer.
        Cut where it is shaded hard: at n, or by more than 50 degrees."""
        a = self._arrays("n")
        if dense is not None:
            a["dense"] = np.broadcast_to(np.asarray(dense, np.float32), (len(self.f),))
        r = _job("unwrap", [a], size=size, margin=margin)
        o = self.copy(uv=r["arrays"]["uv"], piece=r["arrays"]["piece"].reshape(-1).view(np.int32))
        o.told = _shown({k: r[k] for k in ("pieces", "coverage", "stretch", "px_per_m", "wrong") if k in r})
        return o

    def normals(self, sharp=50):
        """A copy with n, (m, 3, 3), by corner, edges sharper than so many degrees left sharp: before a bake, which is made for them; and with uv also t, tangents (m, 3, 4) as engines make them."""
        r = _job("normals", [self._arrays()], sharp=sharp)["arrays"]
        return self.copy(n=r["n"], t=r.get("t"))

    def bake(self, high=None, size=1024, want=None, by=None, cage=None, margin=None, sharp=60):
        """What `high` has, as pictures on this one's uv, (size, size, 3) or (size, size); row 0 is the top, uv v = 1. want, of these:
        normal (green up), color, ao, edge, cavity, thin, proud (each "edge=.004": how far, metres), height (metres out), p, n (where and which way, floats),
        face, mat (numbers of high's triangles, not of this one's; -1 for none), mask. Left out: normal, ao and, if high has c, color. No high: of itself, to paint by your own code.
        by: your own numbers by point of high's, {"warts": (n,) or (n, k)}: each a picture of floats under its name, carried past the pieces' edges.
        Fields are 0..255: edge 255 on an edge, 0 that far beside it; cavity 255 in a hollow; ao 255 in the open. What is wrong is printed, and in told["wrong"].
        With no n of its own it is shaded as write() has it then: sharp where it turns by more than 50 degrees."""
        of = high if high is not None else self
        want = list(want.replace(",", " ").split() if isinstance(want, str) else want or (["normal"] if high is not None else []) + ["ao"] + (["color"] if of.c is not None else []))
        files = [self._arrays("n", "mat", *(() if high is not None else ("c",)))] + ([high._arrays("n", "mat", "c")] if high is not None else [])
        kept = {k: np.asarray(x, np.float32) for k, x in (by or {}).items()}
        for k, x in kept.items():
            if x.ndim not in (1, 2) or len(x) != len(of.v):
                raise Wrong(f"by: {k} is {x.shape}, and it is ({len(of.v)},) or ({len(of.v)}, k), a number or more a point" + (" of high's" if high is not None else ""))
        if kept:
            files[-1]["by"] = np.concatenate([x.reshape(len(x), -1) for x in kept.values()], 1)
        r = _job("bake", files, size=size, want=want, cage=cage, margin=margin, sharp=sharp, mats=of.mats, lows=self.mats)
        o = {k: x[..., 0] if x.ndim == 3 and x.shape[2] == 1 else x for k, x in r["arrays"].items()}
        if kept:
            all_, at = r["arrays"]["by"].reshape(size, size, -1), 0
            o.pop("by")
            for k, x in kept.items():
                wide = 1 if x.ndim == 1 else x.shape[1]
                o[k], at = all_[..., at] if x.ndim == 1 else all_[..., at:at + wide], at + wide
        # How its pieces lie is the mesh's own: said once of these UVs, whatever is baked on them after.
        lies = hash((self.uv.shape, self.uv.tobytes()))
        r["wrong"] = [x for x in r.get("wrong", ()) if not x.startswith(("bake_room", "bake_edge")) or (lies, x[:9]) not in _heard]
        _heard.update((lies, x[:9]) for x in r["wrong"] if x.startswith(("bake_room", "bake_edge")))
        # A file's stuffs one by one against the whole for their shade alone: a fault that many have is said of the first; told has all.
        if high is not None and not by and not {"normal", "color", "height", "p", "n"} & set(want):
            _heard.update(x for x in r["wrong"] if ("shade", x[:9]) in _heard)
            _heard.update([("shade", x[:9]) for x in r["wrong"]])
        if not r["wrong"]:
            del r["wrong"]
        self.told = _Seen(_shown({k: r[k] for k in ("missed", "cage", "px_per_m", "stretch", "wrong") if k in r}))
        return o

    def dented(self, height, normal=None):
        """The normal picture of `height`, (size, size) metres out of the skin by pixel, on this one's uv: what is too small for triangles. normal: one of bake()'s
        that it goes over."""
        h = np.asarray(height, np.float32)
        if h.ndim != 2 or h.shape[0] != h.shape[1] or h.dtype.kind != "f":
            raise Wrong(f"height is {h.shape}, and it is (size, size), metres")
        size = len(h)
        if normal is not None and np.shape(normal)[:2] != h.shape:
            raise Wrong(f"height is {h.shape} and normal {np.shape(normal)}: they are to be alike")
        face = self.bake(size=size, want="face")["face"]
        a, b = self.v[self.f[:, 1:]] - self.v[self.f[:, :1]], self.uv[:, 1:] - self.uv[:, :1]
        by = b[:, 0, 0] * b[:, 1, 1] - b[:, 0, 1] * b[:, 1, 0]
        by = np.where(np.abs(by) < 1e-20, 1e-20, by)[:, None]
        # Metres of skin for one of uv, along u and along v.
        u, v = (np.linalg.norm(x, axis=1) for x in ((a[:, 0] * b[:, 1, 1:] - a[:, 1] * b[:, 0, 1:]) / by, (a[:, 1] * b[:, 0, :1] - a[:, 0] * b[:, 1, :1]) / by))
        on = face >= 0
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
            return np.where(all_on, np.clip(fine, -top, top), o) * size
        x, y = -slope(1) / np.maximum(u, 1e-12)[face], slope(0) / np.maximum(v, 1e-12)[face]
        if normal is not None:
            n = np.asarray(normal)
            n = n / np.float32(127.5) - 1 if n.dtype == np.uint8 else n * np.float32(2) - 1
            z = np.maximum(n[..., 2], .05)
            x, y = x + n[..., 0] / z, y + n[..., 1] / z
        else:
            # A step of the picture is .45 degrees: a relief under half of it nearly everywhere is gone, and its maker would not know.
            steep = np.hypot(x, y)[on]
            some = steep[steep > 1e-6]
            if len(some) > .5 * len(steep) and np.median(some) < .0035 and np.percentile(some, 99.5) < .035:
                print(f"relay_art: dented: this relief is only {np.degrees(np.median(some)):.2g} degrees steep in its middle, and a normal picture holds nothing under .25: "
                      f"{100 * np.mean(some < .0039):.0f} % of it is lost. Brushed metal is about .5 to 2 degrees: height times {.01 / np.median(some):.1g}", file=sys.stderr)
        o = np.stack([np.where(on, x, 0), np.where(on, y, 0), np.ones_like(h)], -1)
        return np.rint((o / np.linalg.norm(o, axis=-1, keepdims=True) * .5 + .5) * 255).astype(np.uint8)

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
        under= clump= curl= stiff= wide= lock= wave= fly= root= tip=, its colours in its pictures; strands= hairs in all, vary= one lighter than the next (.25). real=True: each hair too, which write() puts beside the
        .glb as <name>_Groom.abc for near by; lines=(k, points, 3): the hairs themselves. Long hair: locks=(k, points, 3), the middle of each lock from its root on, as you drew it: it is filled
        with hairs that fall into smaller locks and fine ends, and what else is said is by lock (lock= its width). They lie on all of this mesh: join to it what
        hair is to go round. told["wrong"]: what cannot look right, and what mends it.
        Other kinds, or how=: what comb() takes, arrays by point too."""
        n = len(self.v)
        numbers = {"length", "lie", "density", "under", "clump", "curl", "stiff", "wide", "lock", "wave", "fly", "root", "tip", "lines", "locks", "strands", "seed", "vary", "real"}
        if (real := options.get("real")) and (kind != "fur" or set(options) - numbers):
            raise Wrong(f"real=True goes with fur by its numbers, and not with {', '.join(sorted(set(options) - numbers)) or kind}", "how= or comb() for the others, as strips")
        if kind == "fur" and set(options) <= numbers:
            by = {**({} if "lines" in options or "locks" in options else {"length": .02}), **options}
            by.pop("real", None)
            drawn = next((k for k in ("locks", "lines") if k in by), None)
            if drawn:
                by[drawn] = np.asarray(by[drawn], np.float32)
                n = len(by[drawn])
            long, body = (float(np.max(x, initial=0)) for x in (by.get("length", 0), np.linalg.norm(np.ptp(self.v, axis=0))))
            if long > max(1, body):
                raise Wrong(f"length is in metres, and {long:g} is longer than all it grows on, {body:.3g} from end to end", "2 cm are length=.02")
            job = {k: by.pop(k) for k in ("strands", "seed", "vary") if k in by}
            for k, x in by.items():
                if k == drawn:
                    continue
                x = np.array([int(x.lstrip("#")[i:i + 2], 16) for i in (0, 2, 4)], np.uint8) if isinstance(x, str) else np.asarray(x)
                by[k] = x if len(np.atleast_1d(x)) == n and x.ndim else np.tile(x, (n, 1) if x.ndim else n)
            skin = {"v": self.v, "f": self.f.astype(np.uint32)}
            r = _job("coat", [skin, by] if drawn else [{**skin, **by}], mat=mat, tris=tris, real=bool(real), **job)
            g = r["arrays"]
            o = Mesh(g["v"], g["f"].astype(np.int64), uv=g["uv"], n=g["n"], mat=mat, _sure=True)
            o.looks = {mat: {"color": g["color"], "normal": g["normal"], "rough": g["orm"][..., 1], "ao": g["orm"][..., 0], "cut": .36, "two_sided": True, "strips": g["color"].shape[1]}}
            o = o if self.bones is None else o.hung(self, _strips=True)
            if real:
                o.hairs = [{**{k: x for k, x in g.items() if k.startswith("hair_")}, "said": r["hair"]}]
            o.told = _shown({k: r[k] for k in ("strands", "wrong") if k in r})
            return o
        by = {k: v for k, v in options.items() if isinstance(v, np.ndarray) and len(v) == n and v.ndim < 3}
        rest = {k: v for k, v in options.items() if k not in by}
        o = self.comb(kind, mat=mat, tris=tris, **({"skin": npz(v=self.v, f=self.f, **by)} if by else {}), **rest)
        return o if self.bones is None else o.hung(self, _strips=True)

    def painted(self, mats, size=1024, high=None, **options):
        """A copy with looks, painted by what the program knows of stuffs: {"Oak": ra.tex.like("oak", wear=.4)}, or your own layers of ra.tex; the form of `high` in
        its pictures. Laid out anew unless uv="keep" .. as texture() of a recipe takes. Its points stay, its uv are new."""
        line = ["a.add(", self, f", {json.dumps(self.mats[0])}).texture(", *_words(mats), f", size={int(size)}"]
        for k, v in {**({"high": [(high, self.mats[0])]} if high is not None else {}), **options}.items():
            line += [f", {k}=", *_words(v)]
        o = _make([*line, ").done(full=True, collide=\"none\", ao=0)"], None, False, True)
        o.mats, o.looks = self.mats[:1], {self.mats[0]: x for x in o.looks.values()}
        return o

    def far(self, tris=(.5, .2, .05), sharp=50):
        """Sparser versions for far away, on the same uv: a list, by share or number of triangles. A closed skin stays closed; of fur and leaves whole ones go and the
        rest are wider. Bones and colours come along, and by carried() of each what else you have by point."""
        r = _job("far", [self._arrays("n", "mat")], tris=[float(x) for x in np.atleast_1d(tris)], mats=self.mats, sharp=sharp)
        o, at, told = self._several(r, self.mats), 0, _shown({k: r[k] for k in ("wrong",) if k in r})
        for m in o:
            # Each point has what the place of this one has that it is on: colours, bones, and by carried() whatever else.
            i, at = slice(at, at + len(m.v)), at + len(m.v)
            m.whence = corners, share = np.asarray(self.f)[r["arrays"]["pfrom"].reshape(-1)[i]].astype(np.int64), r["arrays"]["pshare"].reshape(-1, 3)[i]
            m.looks, m.told = dict(self.looks), dict(told)
            if self.c is not None:
                m.c = np.rint((self._shades()[corners] * share[..., None]).sum(1)).astype(np.uint8)
            if self.bones is not None:
                m.bones = self.bones
                m.joints, m.weights = _most(np.asarray(self.joints)[corners].reshape(len(m.v), -1), (np.asarray(self.weights)[corners] * share[..., None]).reshape(len(m.v), -1))
        return o

    def collide(self, how="mesh", pieces=8):
        """What an engine collides with, a list of convex meshes: "mesh" its own shape, openings open; "convex" at most so many pieces; "hull" "box" "ball" "capsule"."""
        return self._several(_job("collide", [self._arrays()], how=how, pieces=pieces), ["Collision"])

    def rig(self, at=None, bones=None, hard=None, drop=None, root=None, only=None):
        """A copy with bones, joints and weights: found from its shape, or where at={"knee_l": (x, y, z), "arm": [(..), (..), (..)]} says. spec("bones")."""
        r = _job("bones", [self._arrays("mat")], at=_plain(at), bones=_plain(bones), hard=hard, drop=drop, base=_plain(root), only=only, mats=self.mats)
        g = r["arrays"]
        o = self.copy(bones=Bones(r["names"], g["up"], g["at"], g["turn"]), joints=g["j"].astype(np.int64), weights=g["w"])
        o.told["notes"] = r.get("notes", [])
        return o

    def posed(self, turns):
        """A copy with bones turned from how they stand: {"arm_l_01": (x, y, z) degrees about its own axes}."""
        b, g = self.bones, []
        rest = [_matrix(b.turn[i], b.at[i]) for i in range(len(b))]
        for i in range(len(b)):
            p = b.up[i]
            local = np.linalg.inv(rest[p]) @ rest[i] if p >= 0 else rest[i]
            if b.names[i] in turns:
                local = local @ _matrix(_quat(turns[b.names[i]]), (0, 0, 0))
            g.append(g[p] @ local if p >= 0 else local)
        by = np.stack([a @ np.linalg.inv(r) for a, r in zip(g, rest)])
        v = np.c_[self.v, np.ones(len(self.v))]
        o = self.copy(v=np.einsum("nk,nkij,nj->ni", self.weights, by[self.joints], v)[:, :3], n=None, t=None)
        for n in turns:
            if n not in b.names:
                raise Wrong(f"there is no bone {n}; there are {', '.join(b.names)}")
        return o

    def write(self, path, mats=None, far=None, collide=None, sockets=None, clips=None, shapes=None, sharp=50):
        """A .glb, its points as they are. mats: {"Oak": {"color": picture or "#8a6b4f", "normal", "rough", "metal", "ao", "glow": pictures or numbers, and what
        material() takes: glass=1, sheer=.5, cut=.4, two_sided=True ..}}. far: meshes, or as far() takes; <name>_LOD1.glb .. beside it. collide: a word of
        collide(), or meshes. sockets: {"grip": (x, y, z)}. With bones: clips {"Wave": {"turn": (frames, bones, 3) degrees or 4, "move": (.., 3), "fps": 30,
        "loop": True}}, from how the bones stand; shapes {"smile": (n, 3)}, how far each point goes. The files written, a list.
        Into Unreal with Relay's ue_model {art}: far, eyes, fur and "loop" come along. Its own import leaves the _LOD files out and turns and mirrors what hangs on a socket."""
        path = os.fspath(path)
        if not path.endswith(".glb"):
            raise Wrong(f"{path} is to end with .glb")
        stem = path[:-4]
        used = [n for i, n in enumerate(self.mats) if (self.mat == i).any()]
        for n in mats or {}:
            if n not in used:
                raise Wrong(f"mats has {n!r}, and no triangle is of it: there is {', '.join(used)}")
        mats = {n: {**self.looks.get(n, {}), **(mats or {}).get(n, {})} for n in used}
        if self.c is not None:
            # A .glb's material knows no colours by point; one that all points of a stuff have is its colour.
            lost, all_ = [], self._shades()
            for n in (n for n in used if not {"color", "like", "glass"} & set(mats[n])):
                x = np.unique(all_[np.unique(self.f[self.mat == self.mats.index(n)])], axis=0)
                if len(x) == 1:
                    mats[n]["color"] = "#%02x%02x%02x" % tuple(x[0])
                else:
                    lost.append(n)
            if lost:
                self.told = _Seen(_shown({"wrong": [f"c: the colours by point of {', '.join(lost)} are not in {path}, and it is white: a file has them as a picture. Fix: "
                                              "m = m.unwrap(1024); m.looks = {.. \"color\": m.bake(want=\"color\")[\"color\"]}"]}))
        a, says, pics = self._arrays("n", "mat"), "", {}
        for i, n in enumerate(self.mats):
            says += _stuff(n, i, dict(mats.get(n, {})), pics)
        o = {"path": path, "name": os.path.basename(stem), "mats": self.mats, "materials": says or None, "sharp": sharp}
        files = [a, pics]
        if self.bones is not None:
            b = self.bones
            pics.update(up=b.up, at=b.at, turn=b.turn, j=np.asarray(self.joints, np.int64), w=np.asarray(self.weights, np.float32))
            o.update(bones=b.names, clips=list(clips or {}), shapes=list(shapes or {}), clip=[])
            for i, c in enumerate((clips or {}).values()):
                c = c if isinstance(c, dict) else {"turn": c}
                if set(c) - {"turn", "move", "fps", "loop"} or (c.get("turn") is None and c.get("move") is None):
                    odd = [str(k) for k in c if k not in ("turn", "move", "fps", "loop")]
                    raise Wrong(f"clips: {list(clips)[i]} has " + (f"{', '.join(odd[:4])}, which {'is a bone' if odd[0] in b.names else 'no clip has'}" if odd else "neither turn nor move"),
                                f'{{"turn": t, "move": m, "fps": 30, "loop": True}}: t[frame, bone] = (x, y, z) degrees, of shape (frames, {len(b)}, 3), a bone by its place in m.bones.names')
                t = np.asarray(c.get("turn"), np.float32) if c.get("turn") is not None else np.zeros((len(c["move"]), len(b), 3), np.float32)
                pics[f"turn{i}"] = _quat(t) if t.shape[-1] == 3 else t
                if c.get("move") is not None:
                    pics[f"move{i}"] = np.asarray(c["move"], np.float32)
                o["clip"].append({"fps": c.get("fps", 30), "loop": bool(c.get("loop", False))})
            for i, s in enumerate((shapes or {}).values()):
                pics[f"shape{i}"] = np.asarray(s, np.float32)
            if collide is not None or sockets:
                raise Wrong("what has bones is collided with by its bones, in the engine, and a socket is a bone of it: leave out collide and sockets")
        else:
            if clips or shapes:
                raise Wrong("clips and shapes go with bones: rig() first")
            o["sockets"] = _plain(sockets) if sockets else None
            hulls = self.collide(collide) if isinstance(collide, str) else list(collide or [])
            if hulls:
                at = np.cumsum([0] + [len(h.v) for h in hulls])
                files.append({"v": np.concatenate([h.v for h in hulls]).astype(np.float32), "f": np.concatenate([h.f + b for h, b in zip(hulls, at)]).astype(np.uint32), "each": np.array([[len(h.v), len(h.f)] for h in hulls], np.uint32)})
        done = [_job("write", [x for x in files if x], **o)["path"]]
        done += self._groomed(stem)
        own = far is not None and not isinstance(np.atleast_1d(far)[0], Mesh)
        for i, m in enumerate(self.far(far) if own else far or []):
            # The nearest one's pictures serve them all.
            plain = {n: {x: y for x, y in mats.get(n, {}).items() if np.ndim(y) < 2} for n in {m.mats[k] for k in np.unique(m.mat)}}
            done += m.copy(looks={}, c=None, hairs=[]).write(f"{stem}_LOD{i + 1}.glb", plain, clips=clips, shapes=self._shapes_on(m, shapes, i + 1), sharp=sharp)
        return done

    def _groomed(self, stem):
        """Its real hairs beside its .glb, as an engine reads them, and what is in them."""
        if not self.hairs or stem.startswith(_FOLDER + "/"):       # a look needs its strips alone
            return []
        a = {k: np.concatenate([h[k] for h in self.hairs]) for k in ("hair_many", "hair_at", "hair_wide", "hair_color")}
        a["hair_group"] = np.repeat(np.arange(len(self.hairs), dtype=np.uint32), [len(h["hair_many"]) for h in self.hairs])
        file, name = f"{stem}_Groom.abc", f"{stem}_Groom.json"
        _job("groom", [a], path=file)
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

    def _filed(self, use, mats):
        name = _path(".glb", "SM_" if self.bones is None else "SK_")
        try:
            self.write(name, mats)
            return use(name)
        finally:
            _gone([name])
            _forgotten(os.path.basename(name)[:-4])

    def _seen(self, op, mats, options):
        def one(p):
            self.told = a = _Seen(ask(op, path=p, **options))
            _offs(a)
            try:
                return picture(a["path"])
            finally:
                _gone(x for x in (a["path"], a.get("preview")) if x)
        return self._filed(one, mats)

    def check(self, mats=None, **options):
        """What is wrong with it as a game's model, worst first, a list of lines; empty when nothing is."""
        def one(p):
            self.told = a = _Seen(ask("check", path=p, **options))
            # Of what has bones the body, what it is as a shape, and each clip have lists of their own.
            all_ = [(c.get("clip"), x) for c in (a, a.get("shape") or {}, *a.get("clips", [])) for x in c.get("findings", [])]
            all_.sort(key=lambda x: not (x[1].startswith("ERROR ") if isinstance(x[1], str) else x[1].get("severity") == "error"))
            lines = [x if isinstance(x, str) else f"{f'{c}: ' if c else ''}{x['check']}: {x['message']}" + (f". Fix: {x['fix']}" if x.get("fix") else "") for c, x in all_]
            return [_turn_words(x.replace(os.path.basename(p)[:-4], "SM_Mesh")) for x in lines]
        return self._filed(one, mats)

    def look(self, view=None, mats=None, name=None, **options):
        """A quick look at all of it, (h, w, 3) uint8, lit and as clay: view "front" "3/4" "below" [turn, tilt] or a list; near= show= light= size= photo= as `look` takes them. What is
        wrong with it is said, and in told["wrong"]. name="SM_Bell": one that is known again, so its cameras stay, and before=True lays the last look beside."""
        if name is None and (options.get("before") or np.shape(options.get("near")) == (2,) and not isinstance(options["near"][0], str)):
            raise Wrong("before= and near=[px, py] are of the last look, and a mesh with no name has none", 'the same name each time: look(name="SM_Bell", before=True)')
        if name is not None and (not name or os.path.basename(name) != name):
            raise Wrong(f"name={name!r}: a name such as SM_Bell, of no folder")
        rel = _path(".glb", "SM_" if self.bones is None else "SK_") if name is None else f"{_FOLDER}/{name}.glb"
        stem = os.path.basename(rel)[:-4]
        try:
            os.makedirs(_real(_FOLDER), exist_ok=True)
            self.write(rel, mats)
            try:
                a = ask("look", path=rel, **({} if view is None else {"from_": view}), **options)
            except Wrong as e:
                raise Wrong(e.why, "that is an option of m.view(), the picture alone: overlay= clip= time= across= size=" if "no option" in e.why or e.why.startswith("size is") else e.fix) from None
            self.told = _Seen(_shown({**a, "wrong": [_turn_words(x.replace(stem, "SM_Mesh") if name is None else x) for x in a.get("wrong", ())]}))
            seen = picture(a["path"])
            if name is None:
                del self.told["path"]       # it is gone at once
            return seen
        finally:
            _gone([rel])
            if name is None:
                _forgotten(stem)

    def view(self, view=None, mats=None, **options):
        """The picture alone, large, of what you name: overlay= "uv" "clay" "faults" .., near= [x, y, z, metres wide], clip= time= size= as `view` takes them; view as in look().
        photo="photo/1.jpg", camera="view.json" (or what stands in it): the photo with its outline on it, and it beside, as seen from there."""
        if isinstance(options.get("camera"), os.PathLike):
            options["camera"] = os.fspath(options["camera"])
        return self._seen("view", mats, {**({} if view is None else {"from_": view}), **options})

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


def _asks(who, f, lo, hi):
    """f in lots, each answer looked at; and the same with what is outside of lo..hi cut off."""
    def says(p):
        o = []
        for i in range(0, len(p), 1 << 18):
            x = np.asarray(f(p[i:i + (1 << 18)]), np.float64)
            if x.shape != (len(p[i:i + (1 << 18)]),):
                raise Wrong(f"{who}: f gave {x.shape} for {p[i:i + (1 << 18)].shape} places, and it is to be one number each")
            if np.isnan(x).any():
                raise Wrong(f"{who}: f is NaN at {p[i + _first(np.isnan(x))[0]].round(4).tolist()}")
            o.append(x)
        return np.concatenate(o) if o else np.zeros(0)

    def at(p):
        return np.maximum(says(p), np.maximum(lo - p, p - hi).max(1)) if len(p) else np.zeros(0)
    return says, at


def surface(f, lo, hi, cell, mat="Body", loose=2, fit=2):
    """The skin of a field of your own, closed: f takes (n, 3) metres and gives n numbers, below 0 inside, about how far the skin is. cell: metres, how fine.
    Where it goes out of lo..hi it is cut flat, and said. Where f grows faster than metres do more is looked at by itself; loose: more if small pieces are missing all the same; fit: how often each point is moved onto the skin, 0 for not at all. A sharp edge of f is sharp here, a blade's too, where it is thinner than a cell."""
    lo, hi = np.float64(lo), np.float64(hi)
    n = np.maximum(np.ceil((hi - lo) / cell).astype(np.int64), 1)
    if not (cell > 0 and (hi > lo).all()):
        raise Wrong("surface: lo is less than hi each way, and cell more than 0, metres")

    ends = lo + .5 * cell, lo + (n - .5) * cell
    says, at = _asks("surface", f, *ends)
    # Said before the long work: the box may be too small by mistake.
    cut = {}
    for k in range(3):
        u = [np.linspace(ends[0][i], ends[1][i], int(min(max(n[i], 2), 40))) for i in range(3)]
        for side in (0, 1):
            u[k] = ends[side][k:k + 1]
            p = np.stack(np.meshgrid(*u, indexing="ij"), -1).reshape(-1, 3)
            p = p[says(p) < 0]
            if len(p):
                cut["xyz"[k] + f" = {ends[side][k]:.4g}"] = p.mean(0).round(4).tolist()
    note = {"cut": ["surface: the skin goes out of lo..hi and is cut flat there: " + ", ".join(f"{a} round {p}" for a, p in cut.items())]} if cut else {}
    if cut:
        _shown({"wrong": note["cut"]})
    o, hole, steep = _skinned(at, lo, n, cell, mat, loose, fit)
    wrong = []
    if steep:
        note["steep"] = "surface: f grows {0:.2g} times as fast as metres do at {1}, and {2:.1f} million places more were asked where it is steep. Fix: divide what is steep there by {0:.2g}".format(*steep)
        _shown({"wrong": [note["steep"]]})
    if hole is not None:
        wrong.append(f"surface: it is open at {hole}: asked twice, f gives two numbers there. Fix: an f of the place alone, not of what else is asked with it (its min(), its mean())")
    o.told = {**note, **(_shown({"wrong": wrong}) if wrong else {})}
    return o


def _camera(camera):
    """Where a photo was taken from, as view.json has it in a file's metres (Y up, the front to +Z), in this module's: place, right, up, away, and half of what is seen across at 1 m."""
    try:
        if isinstance(camera, (str, os.PathLike)):
            with open(_real(os.fspath(camera))) as o:
                camera = json.load(o)
        at, to = (np.float64(camera[k])[[0, 2, 1]] * [1, -1, 1] for k in ("from", "to"))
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
    lo, hi = np.float64(lo), np.float64(hi)
    if not (hi > lo).all():
        raise Wrong("seen: lo is less than hi each way, metres")
    names = {"front": (0, 0), "side": (90, 0), "back": (180, 0), "top": (0, 90), "3/4": (35, 20)}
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
            piece = np.float64(piece) * np.r_[whole, whole]
        part = np.float64(piece)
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
    e = np.float64([[1, 1, 1], [1, -1, -1], [-1, 1, -1], [-1, -1, 1]]) * px * .6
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
    q = np.float64([0, 0, 1, 1] if piece is None else piece)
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


def _skinned(at, lo, n, cell, mat, loose, fit):
    """The skin of a field that is above 0 all round; a place where it is open, or None; and where f is steep, if that cost something: (times, place, asked more), or None."""
    # Coarse blocks first, and finer ones only where the skin may be: told by how far f says it is, and by how fast f changes from one block to the next.
    size = 64
    while size > 4 and size > n.max():
        size //= 4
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
            fast = np.maximum(fast, np.linalg.norm([at(middle + x) - y[there] for x in np.eye(3) * .5 * cell], axis=0) / (.5 * cell))
        on = far < np.maximum(loose, 1.5 * fast) * size * cell * .87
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
    seen, bare, went = np.unique(b // 4 @ row), np.ones(len(b), bool), 0
    # Some blocks at a time, and of them only the cells the skin goes through are kept: a fine skin would not fit otherwise.
    held, low, high = [], False, False
    while len(b):
        beside = []
        for i in range(0, len(b), 1 << 14):
            u = b[i:i + (1 << 14)]
            keys, corner = np.unique((u @ step)[:, None] + grid @ step, return_inverse=True)
            corner = corner.reshape(-1, 125)
            x = at(lo + np.stack([keys % step[1], keys // step[1] % (n[1] + 2), keys // step[2]], -1) * cell)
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
        seen = np.union1d(seen, b)
        b = 4 * np.stack([b % row[1], b // row[1] % many[1], b // row[2]], -1)
    vain, steep = np.nonzero(wide & bare)[0], None
    if len(vain) > max(40000, len(whole) / 3):
        i = vain[fast[vain].argmax()]
        steep = float(fast[i]), (lo + (whole[i] + 2) * cell).round(4).tolist(), 64e-6 * len(vain)
    if not sum(len(h[0]) for h in held):
        raise Wrong("surface: f is " + ("below 0" if low and not high else "above 0") + " all over: nothing of its skin lies between lo and hi", "f is below 0 inside, in metres; a larger loose")
    c, keys, y, kind = (np.concatenate(h) for h in zip(*held))
    _, first, corner = np.unique(keys, return_index=True, return_inverse=True)
    corner, x = corner.reshape(-1, 8), y.reshape(-1)[first]
    del held, keys, y, first
    many, of = _patches()
    first = np.cumsum(many[kind]) - many[kind]
    v, w = np.zeros((int(many[kind].sum()), 3)), np.zeros(int(many[kind].sum()))
    each = []
    for i, (a, d, k) in enumerate(_EDGES):
        r = np.nonzero(of[kind, i] >= 0)[0]
        p, q = x[corner[r, a]], x[corner[r, d]]
        g = c[r] + np.float64([a & 1, a >> 1 & 1, a >> 2])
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
        t = np.float64([[1, 1, 1], [1, -1, -1], [-1, 1, -1], [-1, -1, 1]]) * h
        y = np.stack([at(v + z) for z in t], -1)
        g = (y @ t) / (4 * h * h)
        d = -y.mean(1, keepdims=True) * g / np.maximum((g * g).sum(1, keepdims=True), 1e-12)
        v += d * np.minimum(1, .5 * cell / np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-30))
    # Cut along the shorter way across; along an edge, where one runs through.
    went = (_sharpened(at, v, q, cell) if fit else np.zeros(len(v), bool))[q]
    short = np.linalg.norm(v[q[:, 0]] - v[q[:, 2]], axis=1) <= np.linalg.norm(v[q[:, 1]] - v[q[:, 3]], axis=1)
    one, two = went[:, 0] & went[:, 2], went[:, 1] & went[:, 3]
    short = np.where(one != two, one, short)
    f_ = np.where(short[:, None], q[:, [0, 1, 2, 0, 2, 3]], q[:, [1, 2, 3, 1, 3, 0]]).reshape(-1, 3)
    o = Mesh(v, f_, mat=mat)
    edge = np.sort(f_[:, [0, 1, 1, 2, 2, 0]].reshape(-1, 2), 1)
    _, i, k = np.unique(edge @ np.int64([len(v), 1]), return_index=True, return_counts=True)
    return o, v[edge[i[k == 1][0], 0]].round(4).tolist() if (k == 1).any() else None, steep


def _sharpened(at, v, q, cell):
    """Edges and points where they are, to the hair: a grid sees nothing of a blade where it is thinner than a cell, so its edge ends early and in steps. Each point of v
    beside which the skin turns back upon itself goes on along the middle of the wedge to where that ends, some cells far at most. Which points went, (n,) bool."""
    went = np.zeros(len(v), bool)
    # Which way each point's own side looks, by the field: the mesh itself is rough there.
    t = np.float64([[1, 1, 1], [1, -1, -1], [-1, 1, -1], [-1, -1, 1]]) * cell * .02
    g = np.stack([at(v + z) for z in t], -1) @ t / (4 * (cell * .02) ** 2)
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


# ---- sums: what a maker's own code asks of millions of places, done by the program's own C within this Python, on all threads
_SUMS = 1                   # what sums_is() answers when both sides mean the same


class _At(ctypes.Structure):
    _fields_ = [("p", ctypes.c_void_p), ("n", ctypes.c_size_t), ("wide", ctypes.c_uint32), ("fine", ctypes.c_uint32), ("threads", ctypes.c_uint32)]


def _sums():
    """The library of sums, and on how many threads: the program writes it out and says where it lies."""
    if "sums" not in _said:
        no = "noise(), cells(), strokes(), outline(), balls() and melt() are not to be had, all else is: "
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
        for name in ("noise", "cells", "strokes", "outline", "balls", "melt"):
            getattr(of, "sums_" + name).restype = ctypes.c_int64
        of.sums_room.restype = ctypes.c_size_t
        _said["sums"] = of, a["threads"]
    return _said["sums"]


def _c(x):
    return None if x is None else ctypes.c_void_p(x.ctypes.data)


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


def noise(p, size=1, octaves=4, rough=.5, seed=0, ridge=False):
    """Smooth noise at places p (.., 3) or (.., 2), as float32: round 0, a third to either side, seldom over 1. size: metres of its largest lumps, or one a column, drawn out:
    (.01, .01, .2). octaves: each half as large as the one before it and `rough` times as strong. ridge: 0 .. 1 instead, sharp crests at 1."""
    p = _places("noise", p)
    size, seed = _sizes("noise", size, p), _seed("noise", seed)
    if not (np.ndim(octaves) == 0 and 1 <= octaves <= 32 and np.ndim(rough) == 0 and 0 <= rough <= 4):
        raise Wrong(f"noise: octaves is {octaves!r} and rough {rough!r}, and they are 1 to 32 and 0 to 4")
    return _summed("noise", p, [np.float32], lambda of, at, room, o: of.sums_noise(at, size, ctypes.c_uint32(int(octaves)), ctypes.c_double(rough), seed, ctypes.c_uint32(bool(ridge)), o))[0]


def cells(p, size=1, seed=0, jitter=1):
    """Cells round strewn points, for cracks, scales, pits, flakes: near, next, which. near, next: how far the nearest point and the second are, in sizes of a cell (next - near
    is 0 on the line between two cells); which: 0 .. 1, a number of that cell's own, by dice. size: metres, or one a column; jitter: 0 for an even grid."""
    p = _places("cells", p)
    size, seed = _sizes("cells", size, p), _seed("cells", seed)
    if not (np.ndim(jitter) == 0 and 0 <= jitter <= 1):
        raise Wrong(f"cells: jitter is {jitter!r}, and it is 0 to 1")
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


def strokes(p, lines, r=0, melt=0, where=False):
    """How far places p are from strokes along lines, below 0 inside, float32: tapered tubes with round ends, or with r=0 the lines themselves. lines: one, points (k, 3), or a
    list of them; (k, 2) where p is flat. r: their radius, one number, one a line, or for each line one a point. melt: metres in which one line flows into another.
    where=True: d, which, along, wide: the nearest line's number, where on it (2.5: halfway from its point 2 to 3; np.interp(along, range(k), yours)) and its radius there."""
    p = _places("strokes", p)
    wide = p.shape[-1] if p.ndim and p.shape[-1] in (2, 3) else 3
    one, lines, first = _strung("strokes", lines, wide, 1)
    try:
        rs = [r] * len(lines) if np.ndim(r) == 0 or one or (len(lines) == 1 and np.shape(r) == (len(lines[0]),)) else list(r)
    except ValueError:      # arrays of unlike lengths
        rs = list(r)
    if len(rs) != len(lines):
        raise Wrong(f"strokes: r is for {len(rs)} lines, and there are {len(lines)}")
    for i, (x, l) in enumerate(zip(rs, lines)):
        x = _numbers("strokes", f"r of line {i}", x)
        if x.shape not in ((), (1,), (len(l),)) or not ((x >= 0) & (x <= 1e9)).all():
            raise Wrong(f"strokes: r of line {i} is {x.shape}, and it is one number, or one for each of its {len(l)} points, 0 or more")
        rs[i] = np.broadcast_to(x, (len(l),))
    v, rs = np.zeros((first[-1], 3)), np.ascontiguousarray(np.concatenate(rs), np.float64)
    v[:, :wide] = np.concatenate(lines)
    melt = _melts("strokes", melt, len(lines), "lines")
    outs = [np.float32, np.int32, np.float32, np.float32] if where else [np.float32]
    o = _summed("strokes", p, outs, lambda of, at, room, d, *w: of.sums_strokes(at, _c(v), _c(rs), _c(first), ctypes.c_uint32(len(lines)), _c(melt), room, d, *(w or (None,) * 3)), room=len(v))
    return tuple(o) if where else o[0]


def outline(p, lines):
    """How far places p (.., 2) are from a drawn outline, below 0 inside, float32. lines: its points (k, 2), closed by itself, or a list of them: pieces, and holes in them."""
    p = _places("outline", p)
    _, lines, first = _strung("outline", lines, 2, 3)
    v = np.ascontiguousarray(np.concatenate(lines))
    return _summed("outline", p, [np.float32], lambda of, at, room, o: of.sums_outline(at, _c(v), _c(first), ctypes.c_uint32(len(lines)), room, o), room=len(v), wide=(2,))[0]


def balls(p, at, r, turn=None, melt=0, where=False):
    """About how far places p (.., 3) are from balls and ellipsoids, below 0 inside, float32. at: their middles, (m, 3) or one; r: one number, (3,) half axes, or for each, (m, 1)
    or (m, 3); turn: (3, 3), its columns the ball's own axes, or one each; melt: metres in which each flows into those before it, or one each.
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
        if turn.shape not in ((3, 3), (m, 3, 3)) or not np.allclose(np.swapaxes(turn, -1, -2) @ turn, np.eye(3), atol=1e-3):
            raise Wrong(f"balls: turn is {turn.shape}, and it is (3, 3) or ({m}, 3, 3), three ways square to each other, each 1 long")
        turn = np.ascontiguousarray(np.broadcast_to(turn, (m, 3, 3)))
    melt = _melts("balls", melt, m, "balls")
    o = _summed("balls", p, [np.float32, np.int32] if where else [np.float32], lambda of, x, room, d, w=None: of.sums_balls(x, _c(at), _c(r), _c(turn), ctypes.c_uint32(m), _c(melt), room, d, w), room=m, wide=(3,))
    return tuple(o) if where else o[0]


def melt(a, b, r):
    """The lesser of two fields, float32, flowing into one where they are nearer than r (metres, or one a place): min(a, b) - h**3 * r / 6, h = max(r - abs(a - b), 0) / r.
    One cut out of the other, its edge as soft: -ra.melt(-a, b, r)."""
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
    most = [x for x in o.met if x["r"] > 1.98 * x["thick"] > 0]
    if most:
        x = min(most, key=lambda x: x["thick"])
        wrong.append(f"r: {len(most)} of {len(o.met)} joints are rounder than their limb allows, as {x['of'][0]}-{x['of'][1]}, and made {x['r']:.3g} m, twice its {x['thick']:.3g} m from middle to skin. Fix: a smaller r=, in metres")
    o.told = _shown({"wrong": wrong} if wrong else {})
    if all(m.bones is not None and m.bones.names == held[0].bones.names for m in held) and held[0].bones is not None:
        o._hung(held[0].bones, {k: _dense(m.joints, m.weights, len(m.bones)) for k, m in zip(names, held)}, 1)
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
            i, at = [bones.names.index(x) for x in chain], np.float64([bones.at[bones.names.index(x)] for x in chain])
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
            at = np.float64(bones.at[b])
            way = _one(_one(at - bones.at[up]) + _one(self.v[own].mean(0) - at))
            q = self.v[own]
            s = (q - at) @ way
            few = np.argsort(abs(s))[:max(8, len(s) // 20)]
            thick = np.median(np.linalg.norm(np.cross(q[few] - at, way), axis=1))
            yield b, up, way, close, max(.9 * wide * thick, 1e-9)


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
        x = np.clip((x * .5 + .5 if vector else x) * 255 + .5, 0, 255).astype(np.uint8)
    return x


def _stuff(name, i, said, pics):
    """The pictures of a material into `pics`, all else of it as the recipe's material() call."""
    for k in ("height", "edge", "cavity", "thin", "proud", "p", "n", "face", "mat", "mask"):
        if np.ndim(said.get(k)) >= 2:
            said.pop(k)         # of bake(), to paint by
    maps = {k: said.pop(k) for k in list(said) if k in ("color", "normal", "glow", "rough", "metal", "ao") and np.ndim(said[k]) >= 2}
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
        c = said.pop("color")
        c = [int(c.lstrip("#")[j:j + 2], 16) for j in (0, 2, 4)] if isinstance(c, str) else [round(255 * x) for x in c]
        pics[f"color{i}"] = np.tile(np.uint8(c), (8, 8, 1))
    return "material(%s%s)\n" % (json.dumps(name), "".join(f", {k}={''.join(_words(v))}" for k, v in said.items())) if said else ""


_NUMS = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
_WIDE = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def _screen(c):
    """Colours as a screen has them, 0..255, of the light a file has."""
    c = np.clip(c, 0, 1)
    return np.rint(255 * np.where(c < .0031308, 12.92 * c, 1.055 * c ** (1 / 2.4) - .055)).astype(np.uint8)


def read(path):
    """A .glb as a Mesh at rest, with its bones and looks: what write() takes as mats, its pictures among them. Any other file: ra.solid.file(path)."""
    b = open(_real(path), "rb").read()
    if b[:4] != b"glTF":
        raise Wrong(f"{path} is no .glb", "ra.solid.file(path) reads .gltf, .fbx, .obj, .ply, .stl and .npz")
    n = int.from_bytes(b[12:16], "little")
    j, at = json.loads(b[20:20 + n]), 28 + n

    def part(i):
        w = j["bufferViews"][i]
        return b[at + w.get("byteOffset", 0):at + w.get("byteOffset", 0) + w["byteLength"]], w.get("byteStride")

    def numbers(i):
        a = j["accessors"][i]
        t, wide, (p, step) = np.dtype(_NUMS[a["componentType"]]), _WIDE[a["type"]], part(a["bufferView"])
        rows = np.lib.stride_tricks.as_strided(np.frombuffer(p, t, offset=a.get("byteOffset", 0)), (a["count"], wide), (step or t.itemsize * wide, t.itemsize))
        return rows / np.float32(np.iinfo(t).max) if a.get("normalized") else rows.copy()

    def image(of):
        p = part(j["images"][j["textures"][of["index"]]["source"]]["bufferView"])[0]
        name = _path(".png")
        try:
            with open(_real(name), "wb") as f:
                f.write(p)
            return picture(name)
        finally:
            _gone([name])
    nodes, up = j.get("nodes", []), {}
    for i, x in enumerate(nodes):
        up.update((k, i) for k in x.get("children", []))

    def stands(i):
        """Where a node stands in the model, 4 by 4."""
        o = np.eye(4)
        while i is not None:
            x, m = nodes[i], np.eye(4)
            if "matrix" in x:
                m = np.float64(x["matrix"]).reshape(4, 4).T
            else:
                m = _matrix(np.float64(x.get("rotation", (0, 0, 0, 1))), x.get("translation", (0, 0, 0)))
                m[:3, :3] = m[:3, :3] * np.float64(x.get("scale", (1, 1, 1)))
            o, i = m @ o, up.get(i)
        return o
    v, f, uv, nn, c, mat, held, many = [], [], [], [], [], [], [], 0
    seen = [i for i, x in enumerate(nodes) if "mesh" in x and not x.get("name", "").startswith(("UCX_", "UBX_", "USP_", "UCP_")) and not x.get("name", "").endswith(("-colonly", "-convcolonly"))]
    skins = {nodes[i]["skin"] for i in seen if "skin" in nodes[i]}
    boned = len(skins) == 1 and all("skin" in nodes[i] for i in seen)
    if skins and not boned:
        _shown({"wrong": [f"{path}: " + ("it has several skeletons" if len(skins) > 1 else "only some of it hangs on bones") + ", and they are not read"]})
    for i in seen:
        node, of = nodes[i], stands(i)
        if "skin" in node:
            bones = j["skins"][node["skin"]]["joints"]
            back = numbers(j["skins"][node["skin"]]["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1) if "inverseBindMatrices" in j["skins"][node["skin"]] else np.eye(4)[None]
            by = np.stack([stands(k) for k in bones]) @ back
        for p in j["meshes"][node["mesh"]]["primitives"]:
            a = p["attributes"]
            if p.get("mode", 4) != 4:
                raise Wrong(f"{path}: a part of it is no plain triangles", "ra.solid.file(path)")
            x = numbers(a["POSITION"]).astype(np.float64)
            k = numbers(p["indices"]).astype(np.int64).reshape(-1, 3) if "indices" in p else np.arange(len(x)).reshape(-1, 3)
            if "skin" in node:
                g, w = numbers(a["JOINTS_0"]).astype(np.int64), numbers(a["WEIGHTS_0"]).astype(np.float64)
                w /= np.maximum(w.sum(1, keepdims=True), 1e-9)
                m = np.einsum("nk,nkij->nij", w, by[g])
                held.append(np.c_[g, w])
            else:
                m = np.broadcast_to(of, (len(x), 4, 4))
            flips = np.linalg.det(m[0, :3, :3]) < 0
            y = np.einsum("nij,nj->ni", np.linalg.inv(m[:, :3, :3]).transpose(0, 2, 1), numbers(a["NORMAL"]).astype(np.float64)) if "NORMAL" in a else None
            x = np.einsum("nij,nj->ni", m[:, :3, :3], x) + m[:, :3, 3]
            k = k[:, ::-1] if flips else k
            v.append(np.c_[x[:, 0], -x[:, 2], x[:, 1]].astype(np.float32))
            f.append(k + many)
            many += len(x)
            mat.append(np.full(len(k), p.get("material", 0)))
            uv.append(numbers(a["TEXCOORD_0"])[k] if "TEXCOORD_0" in a else None)
            c.append(numbers(a["COLOR_0"])[:, :3].astype(np.float32) if "COLOR_0" in a else np.ones((len(x), 3), np.float32))
            nn.append(None if y is None else (np.stack([y[:, 0], -y[:, 2], y[:, 1]], -1) / np.maximum(np.linalg.norm(y, axis=1, keepdims=True), 1e-30))[k].astype(np.float32))
    if not v:
        raise Wrong(f"{path} has no mesh")
    v, f = np.concatenate(v), np.concatenate(f)
    # One point where corners meet, but not of what is held or coloured otherwise there.
    shades = np.concatenate(c) if any(x.min() < 1 for x in c) else None
    held = np.concatenate(held) if boned else None
    _, one, to = np.unique(np.concatenate([x for x in (v, shades, held) if x is not None], 1), axis=0, return_index=True, return_inverse=True)
    f = to.reshape(-1)[f]
    o = Mesh(v[one], f, n=np.concatenate(nn) if all(x is not None for x in nn) else None, c=None if shades is None else _screen(shades[one]), mat=np.concatenate(mat),
             mats=[m.get("name", "Body") for m in j.get("materials", [{}])], _sure=True)
    if boned:
        # Each after the one it hangs on; what lies between two of them, and is no bone, is left out.
        def over(k):
            k = up.get(k)
            while k is not None and k not in bones:
                k = up.get(k)
            return -1 if k is None else k
        order, depth = [], {}
        for k in bones:
            q, n_ = k, 0
            while q != -1:
                q, n_ = over(q), n_ + 1
            depth[k] = n_
        order = bones if all(over(k) == -1 or bones.index(over(k)) < i for i, k in enumerate(bones)) else sorted(bones, key=lambda k: depth[k])
        place = {k: i for i, k in enumerate(order)}
        g = [stands(k) for k in order]
        turn = [_turn(m[:3, :3] / np.maximum(np.linalg.norm(m[:3, :3], axis=0), 1e-30)) for m in g]
        o.bones = Bones([nodes[k].get("name", f"bone_{k}") for k in order], [place.get(over(k), -1) for k in order], [(m[0, 3], -m[2, 3], m[1, 3]) for m in g], [(x, -z, y, w) for x, y, z, w in turn])
        o.joints, o.weights = np.array([place[k] for k in bones])[held[one, :4].astype(np.int64)], held[one, 4:].astype(np.float32)
    if all(x is not None for x in uv):
        o.uv = np.concatenate(uv) * np.float32([1, -1]) + np.float32([0, 1])
    o.looks = {}
    for m in j.get("materials", []):
        q, e, s = m.get("pbrMetallicRoughness", {}), m.get("extensions", {}), {}
        said = {"rough": q.get("roughnessFactor", 1.), "metal": q.get("metallicFactor", 1.)} if q else {}
        if "baseColorTexture" in q:
            said["color"] = image(q["baseColorTexture"])
        elif "baseColorFactor" in q:
            said["color"] = tuple(round(float(x * 12.92 if x <= .0031308 else 1.055 * x ** (1 / 2.4) - .055), 4) for x in q["baseColorFactor"][:3])
        if "normalTexture" in m:
            said["normal"] = image(m["normalTexture"])
        if "metallicRoughnessTexture" in q:
            x = image(q["metallicRoughnessTexture"])
            said.update(rough=x[..., 1], metal=x[..., 2])
            if "occlusionTexture" in m:
                said["ao"] = x[..., 0]
        if "emissiveTexture" in m:
            said["glow"] = image(m["emissiveTexture"])
        if m.get("alphaMode") == "MASK":
            said["cut"] = m.get("alphaCutoff", .5)
        if m.get("alphaMode") == "BLEND" and q.get("baseColorFactor", [1])[-1] < 1:
            said["sheer"] = round(1 - q["baseColorFactor"][-1], 4)
        if m.get("doubleSided"):
            said["two_sided"] = True
        if (strips := m.get("extras", {}).get("relay", {}).get("strips")):
            said["strips"] = strips
        o.looks[m.get("name", "Body")] = said
        for have, of, what in (("KHR_materials_transmission", "transmissionFactor", "glass"), ("KHR_materials_clearcoat", "clearcoatFactor", "coat"), ("KHR_materials_clearcoat", "clearcoatRoughnessFactor", "coat_rough"), ("KHR_materials_ior", "ior", "ior"),
                               ("KHR_materials_emissive_strength", "emissiveStrength", "power"), ("KHR_materials_diffuse_transmission", "diffuseTransmissionFactor", "through")):
            if of in e.get(have, {}):
                said[what] = e[have][of]
    return o


def picture(path):
    """A .png, .jpg or .webp as an array, (h, w, 3 or 4) uint8."""
    x = ask("door", do="pixels", of=[path])
    try:
        with np.load(_real(x["out"])) as z:
            return z["pixels"]
    finally:
        _gone([x["out"]])


# ---- loose pieces, and things broken (heap.py)
__all__ += ["heap", "broken"]


def _one_behind_another(meshes, *also):
    """Meshes as one file: their arrays one behind another, `each` how many points and triangles every one has. And the names of all their materials."""
    names = list(dict.fromkeys(n for m in meshes for n in m.mats))
    at = np.cumsum([0] + [len(m.v) for m in meshes])
    a = {"v": np.concatenate([m.v for m in meshes]).astype(np.float32), "f": np.concatenate([m.f + b for m, b in zip(meshes, at)]).astype(np.uint32),
         "mat": np.concatenate([np.array([names.index(n) for n in m.mats], np.uint32)[m.mat] for m in meshes]), "each": np.array([[len(m.v), len(m.f)] for m in meshes], np.uint32)}
    if "uv" in also:
        a["uv"] = np.concatenate([m.uv if m.uv is not None else np.zeros((len(m.f), 3, 2)) for m in meshes]).astype(np.float32)
    return a, names


def _several_of(x, what):
    x = [x] if isinstance(x, Mesh) else list(x)
    for i, m in enumerate(x):
        if not isinstance(m, Mesh):
            raise Wrong(f"{what}[{i}] is a {type(m).__name__}, and it is to be a Mesh")
        m.right()
    return x


class Heap:
    """Where each piece lies: of (which mesh), at, turn (x y z w), size: a point p of its mesh is at + turn(p * size). seen: 0 to 1, how much of it one sees. mesh: all joined, the core not;
    core: what is filled in under them, a Mesh of the material "Core" with uv in metres, or None. told: in_core, hidden, lost, rocking."""
    def __init__(self, pieces, light, use, r):
        g = r["arrays"]
        self.pieces, self._light, self._use = pieces, light, use
        self._shown = None
        self.of, self.size, self.seen = (g[k].reshape(-1) for k in ("of", "size", "seen"))
        self.at, self.turn, self._all = g["at"], g["turn"], None
        self.core = None
        if "cv" in g:
            v, f = g["cv"], g["cf"].astype(np.int64)
            self.core = Mesh(v, f, uv=v[f][..., :2], mat="Core", _sure=True)

    def __len__(self): return len(self.of)

    def joined(self, which=None):
        """Those of these numbers as one mesh, all of them if none are said."""
        which = np.arange(len(self.of)) if which is None else np.asarray(which)
        parts, back = [], []
        kind = self.of[which] * 2 + self._use[which]
        for k in np.unique(kind):
            m, w = (self._light if k & 1 else self.pieces)[k >> 1], which[kind == k]
            x, y, z, q = (self.turn[w].astype(np.float64)).T
            R = np.stack([1 - 2 * (y * y + z * z), 2 * (x * y - q * z), 2 * (x * z + q * y), 2 * (x * y + q * z), 1 - 2 * (x * x + z * z), 2 * (y * z - q * x), 2 * (x * z - q * y), 2 * (y * z + q * x), 1 - 2 * (x * x + y * y)], -1).reshape(-1, 3, 3)
            n = len(w)
            o = Mesh((np.einsum("nij,vj->nvi", R, m.v.astype(np.float64)) * self.size[w][:, None, None] + self.at[w][:, None]).reshape(-1, 3).astype(np.float32),
                     (m.f[None] + (np.arange(n) * len(m.v))[:, None, None]).reshape(-1, 3), mat=np.tile(m.mat, n), mats=m.mats, _sure=True)
            o.uv = None if m.uv is None else np.tile(m.uv, (n, 1, 1))
            o.c = None if m.c is None else np.tile(m._shades(), (n, 1))
            o.n = None if m.n is None else np.einsum("nij,fkj->nfki", R, m.n).reshape(-1, 3, 3).astype(np.float32)
            o.looks = m.looks
            if self._shown is not None:
                o = _without(o, np.concatenate([self._shown[k & 1][i:i + len(m.f)] for i in self._from[k & 1][w]]))
            parts.append(o)
        return _put_together(parts)

    @property
    def mesh(self):
        if self._all is None:
            self._all = self.joined()
        return self._all


def _put_together(parts):
    """Meshes as one, nothing cut: points, uv, ways, colours and stuffs as they were."""
    if not parts:
        raise Wrong("there is nothing to put together")
    names, at = list(dict.fromkeys(n for m in parts for n in m.mats)), np.cumsum([0] + [len(m.v) for m in parts])
    o = Mesh(np.concatenate([m.v for m in parts]), np.concatenate([m.f + b for m, b in zip(parts, at)]), mat=np.concatenate([np.array([names.index(n) for n in m.mats])[m.mat] for m in parts]), mats=names, _sure=True)
    if any(m.uv is not None for m in parts):
        o.uv = np.concatenate([m.uv if m.uv is not None else np.zeros((len(m.f), 3, 2), np.float32) for m in parts])
    if all(m.n is not None for m in parts):
        o.n = np.concatenate([m.n for m in parts])
    if any(m.c is not None for m in parts):
        o.c = np.concatenate([m._shades() if m.c is not None else np.full((len(m.v), 3), 255, np.uint8) for m in parts])
    for m in parts:
        o.looks.update(m.looks)
    return o


def heap(pieces, on=(), n=None, at=None, over=1., size=1., tris=None, core=True, cover=None, steep=35, of=None, seed=1):
    """Your meshes let fall onto your ground and walls and left where they rest: a Heap. n: how many, of all or [of each]; at: (x, y), (x, y, z) from no higher than z, or a list of
    (x, y, z or None, how wide, how much); over: how wide where at does not say; size: (.6, 1.4) from, to, or a list of those. No at: each once, from where it is. What lies deep is no
    pieces but Heap.core, `cover` metres under the top. tris: no more than so many, by lighter ones where one hardly sees them. of="brick": what they weigh and rub as."""
    pieces, on = _several_of(pieces, "pieces"), _several_of(on, "on")
    if not pieces:
        raise Wrong("heap() is given no pieces")
    k = len(pieces)
    size = [s if np.ndim(s) else (s, s) for s in (size if isinstance(size, (list, np.ndarray)) else [size] * k)]
    if at is not None:
        at = [at] if np.ndim(at[0]) == 0 else at
        at = [[*(None if x is None else float(x) for x in p), *(None, float(over), 1.)[len(p) - 2:]] for p in at]
        n = 200 if n is None else n
        n = [int(n) // k + (i < int(n) % k) for i in range(k)] if np.ndim(n) == 0 else [int(x) for x in n]
    elif n is not None:
        raise Wrong("heap(n=) goes with at=, where they fall", "at=(x, y), over=2")
    a, names = _one_behind_another(pieces)
    light = pieces if tris is None else [m.fewer(tris=max(12, int(len(m.f) * .3))) if len(m.f) > 14 else m for m in pieces]
    under = [{x: y for x, y in _one_behind_another(on)[0].items() if x in "vf"}] if on else []
    r = _job("heap", [a] + under, n=n, sizes=[[float(x) for x in s] for s in size], at=at, core=bool(core), cover=cover, steep=steep, stuff=of, tris=None if tris is None else tris * .8, cost=[len(m.f) * .7 + 1 for m in light], seed=seed, mats=names)
    o = Heap(pieces, light, np.zeros(len(r["arrays"]["of"]), np.int64), r)
    o.told = {x: r[x] for x in ("in_core", "lost", "rocking") if x in r}
    if o.core is not None and (len(o.core.f) > 400 or (tris and len(o.core.f) > tris // 6)):       # a smooth thing, and mostly covered
        o.core = o.core.fewer(tris=max(20, min(max(200, len(o.core.f) // 3), int(tris) // 6 if tris else 10**9)))
    shown = o.seen > 0
    if at is not None:
        o.told["hidden"] = int((~shown).sum())
        o._only(shown)
    if tris is not None:
        o._no_more_than(int(tris) - (0 if o.core is None else len(o.core.f)), under)
        if not len(o):
            raise Wrong(f"no piece is left within tris={tris}", "more tris, or pieces of fewer")
    return o


def _only(self, which):
    for k in ("of", "at", "turn", "size", "seen", "_use"):
        setattr(self, k, getattr(self, k)[which])


def _without(m, stay):
    """The triangles that stay, and only the points that they need."""
    used, f = np.unique(m.f[stay], return_inverse=True)
    o = Mesh(m.v[used], f.reshape(-1, 3), mat=m.mat[stay], mats=m.mats, _sure=True)
    o.uv, o.n, o.c, o.looks = None if m.uv is None else m.uv[stay], None if m.n is None else m.n[stay], None if m.c is None else m.c[used], m.looks
    if m.joints is not None:
        o.bones, o.joints, o.weights = m.bones, m.joints[used], m.weights[used]
    return o


def _open(m):
    """Has it an edge with a triangle on one side only?"""
    n, e = len(m.v), np.concatenate([m.f[:, [0, 1]], m.f[:, [1, 2]], m.f[:, [2, 0]]]).astype(np.int64)
    return not np.array_equal(np.sort(e[:, 0] * n + e[:, 1]), np.sort(e[:, 1] * n + e[:, 0]))


def _no_more_than(self, tris, on, go=0):
    """The sides that nobody sees go, then lighter pieces, then fewer: those of which one sees least first."""
    if np.array([len(m.f) for m in self.pieces])[self.of].sum() <= tris or not len(self.of):
        return
    self._shown, from_, shown, many = None, [], [], []
    for use in (1, 0):
        self._use[:] = use
        each = np.array([len(m.f) for m in (self._light if use else self.pieces)])[self.of]
        order = np.argsort(self.of, kind="stable")       # as joined() lays them
        f = np.zeros(len(order), np.int64)
        f[order] = np.cumsum(each[order]) - each[order]
        a, _ = _one_behind_another([self.joined()])
        a["mat"] = np.repeat(np.array([_open(m) for m in (self._light if use else self.pieces)], np.uint32)[self.of[order]], each[order])
        s = _job("shown", [{k: a[k] for k in ("v", "f", "mat")}] + on, mats=["closed", "open"])["arrays"]["shown"].reshape(-1).astype(bool)
        from_.insert(0, f)
        shown.insert(0, s)
        many.insert(0, np.add.reduceat(s.astype(np.int64), f[order])[np.argsort(order, kind="stable")])
        if use and many[0].sum() > tris:        # all are to be the lighter ones
            from_, shown, many = from_ * 2, shown * 2, many * 2
            break
    full, light = many
    self._use[:] = 0
    self._shown, self._from = shown, from_
    some = full + light > 0
    order = np.argsort(self.seen * self.size * full ** .5, kind="stable")
    need = full.sum() - tris
    if need > 0:
        k = len(order) if light.sum() > tris else min(int(np.searchsorted(np.cumsum((full - light)[order]), need)) + 1, len(order))
        self._use[order[:k]] = 1
        self.told["lighter"] = k
        now = np.where(self._use, light, full)
        if now.sum() > tris:
            order = np.argsort(self.seen, kind="stable")       # not by size: the small ones between the large are what makes it rubble
            gone = int(np.searchsorted(np.cumsum(now[order]), now.sum() - tris)) + 1
            some[order[:gone]] = False
            self.told["left_out"] = self.told.get("left_out", 0) + gone
            if not go:       # what lay behind them shows now
                self._use[:], self._shown = 0, None
                self._only(some)
                return self._no_more_than(tris, on, go + 1)
    self._from = [f[some] for f in from_]
    self._only(some)


Heap._only, Heap._no_more_than = _only, _no_more_than


def broken(self, of="brick", along=None, at=None, keep=None, bite=.5, much=None, band=None, out=None, on=None, brick=None, joint=.01, mat="Broken", mortar=None, most=400, tris=None, seed=1):
    """A wall, coat, board or pot of yours broken in the manner of of= ("brick", "plaster", "wood", "stone", "glass"): what stands, and [the pieces that fell], each where it was, for
    heap(). along: a line past which it is gone (keep: a place that stays; else the larger side); at: a hole, or [holes] of radius bite; bite: how large the largest bites are.
    brick: (long, high, deep) with the joint, the first course at the wall's foot. A list of single bricks for a wall: a list stands; mortar="Mortar": that between them.
    plaster: much=.3 of it off all over, out=(0, -1, 0) the way it looks; of two coats the outer with the same seed and much and band=.05: gone so much farther.
    on=: what holds it. Plaster: the wall behind it, none hangs in the air. Bricks: whatever they lean on besides the ground under them: a wall that goes on, a floor.
    tris: of what stands of a list, seen from outside, about so many: the bricks away from the break go plain first, then those by it; no
    further than it can go unseen, which is about half."""
    one = isinstance(self, Mesh)
    parts = _several_of(self, "broken()")
    if not parts:
        raise Wrong("broken() is given nothing")

    def places(x):
        return None if x is None else [[float(c) for c in p] for p in ([x] if np.ndim(x[0]) == 0 else x)]
    a, names = _one_behind_another(parts, "uv")
    names += [n for n in dict.fromkeys((mat, mortar)) if n and n not in names]
    on = [] if on is None else _several_of(on, "on")
    r = _job("broken", [a] + ([{x: y for x, y in _one_behind_another(on)[0].items() if x in "vf"}] if on else []), stuff=of, along=places(along), at=places(at), keep=places(keep), out=places(out), bite=bite, much=much, band=band, brick=None if brick is None else [[float(brick[0]), float(brick[2]), float(brick[1])]], joint=joint,
             slot=names.index(mat), mortar=bool(mortar), mortar_slot=names.index(mortar) if mortar else 0, most=most, seed=seed)["arrays"]
    has, pieces, v0, f0 = any(m.uv is not None for m in parts), [], 0, 0
    for (nv, nf), of_, lump, fell in zip(r["each"].astype(np.int64), r["from"].reshape(-1), r["lump"].reshape(-1), r["fell"].reshape(-1)):
        l = r["mat"].reshape(-1)[f0:f0 + nf].astype(np.int64)
        used = np.unique(l)
        o = Mesh(r["v"][v0:v0 + nv], r["f"][f0:f0 + nf].astype(np.int64) - v0, uv=r["uv"][f0:f0 + nf] if has or mat in [names[i] for i in used] else None, mat=np.searchsorted(used, l), mats=[names[i] for i in used], _sure=True)
        src = parts[of_] if of_ < len(parts) else None
        if src is not None:
            o.looks.update(src.looks)
            if src.c is not None:       # each point as the nearest of its brick or wall was
                s = src._shades()
                o.c = np.concatenate([s[((src.v[None] - p[:, None]) ** 2).sum(-1).argmin(1)] for p in np.array_split(o.v, len(o.v) * len(src.v) // 4000000 + 1)])
        pieces.append((o, int(of_), int(lump), bool(fell)))
        v0, f0 = v0 + nv, f0 + nf
    if one:
        if tris is not None:
            pieces = [(o.fewer(tris=max(12, int(tris))) if not fell and len(o.f) > tris else o, a, b, fell) for o, a, b, fell in pieces]
        up = [o for o, _, _, fell in pieces if not fell]
        return (_put_together(up) if up else None), [o for o, _, _, fell in pieces if fell]
    stands, lumps, near = [], {}, []
    if "is" not in r:
        return [o for o, _, _, fell in pieces if not fell], [o for o, _, _, fell in pieces if fell]
    for m, what, by_it, lump, by, turn in zip(parts, r["is"].reshape(-1), r["near"].reshape(-1), r["part_lump"].reshape(-1), r["by"].astype(np.float64), r["turn"].astype(np.float64)):
        if what == 1:
            lumps.setdefault(int(lump), []).append(m)
        elif what == 0:
            if by.any() or turn.any():
                R = _matrix(np.append(turn / 2, 1.) / np.sqrt(1 + (turn ** 2).sum() / 4), (0, 0, 0))[:3, :3]
                mid = (m.v.min(0) + m.v.max(0)) / 2
                m = m.copy(v=((m.v - mid) @ R.T + mid + by).astype(np.float32), n=None if m.n is None else (m.n @ R.T).astype(np.float32))
            stands.append(m)
            near.append(bool(by_it))
    for o, _, lump, fell in pieces:
        if fell:
            lumps.setdefault(lump, []).append(o)
        else:
            stands.append(o)
            near.append(True)
    if tris is not None and stands:
        stands = _plainer(stands, near, int(tris))
    return stands, [_put_together(lumps[k]) if len(lumps[k]) > 1 else lumps[k][0] for k in sorted(lumps)]


def _squared(m):
    """A brick as its plain box: its sides where most of its points lie, whatever is chipped off it, and the faces that vanish by it left out."""
    p = m.v[m.f].astype(np.float64)
    n = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
    a = n[np.argmax((n * n).sum(1))]
    a = a / np.linalg.norm(a)
    n = n - np.outer(n @ a, a)
    b = n[np.argmax((n * n).sum(1))]
    if not np.linalg.norm(b) > 0:
        return m.fewer(tris=12)
    b = b / np.linalg.norm(b)
    turn = np.stack([a, b, np.cross(a, b)])
    q = m.v @ turn.T
    lo, hi = q.min(0), q.max(0)
    high = q > (lo + hi) / 2
    at = high @ np.array([1, 2, 4])
    f = at[m.f]
    keep = (f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 2] != f[:, 0])
    # A broken one is no box.
    if keep.sum() != 12 or len(np.unique(at)) != 8:
        return m.fewer(tris=max(12, len(m.f) // 3))
    o = _without(m, keep)
    side = np.array([[np.median(q[high[:, k] == s, k]) for k in range(3)] for s in (False, True)])
    corner = side[(np.arange(8)[:, None] >> np.arange(3)) & 1, np.arange(3)] @ turn
    return o.copy(v=corner[(o.v @ turn.T > (lo + hi) / 2) @ np.array([1, 2, 4])].astype(np.float32))


def _plainer(stands, near, tris):
    """The bricks of a wall with fewer triangles, those away from the break first, until no more than tris show."""
    made = {}

    def fewer(m, n):
        # Most are the same few bricks set down again.
        key = (n, m.f.tobytes(), (m.v - m.v[0]).round(3).tobytes(), m.mat.tobytes()) + tuple(None if x is None else x.tobytes() for x in (m.uv, m.c))
        if key not in made:
            made[key] = _squared(m) if n == 12 else m.fewer(tris=n), m.v[0]
        o, at = made[key]
        return o.copy(v=(o.v + (m.v[0] - at)).astype(np.float32))
    for far, by in ((None, None), (.3, None), (12, None), (12, .6), (12, .4)):
        now = [m if (k := by if n else far) is None or len(m.f) <= 12 else fewer(m, max(12, int(k) if k > 1 else int(len(m.f) * k))) for m, n in zip(stands, near)]
        if len(outside(_put_together(now)).f) <= tris:
            break
    return now


def outside(self, on=()):
    """Without the sides that nobody sees from outside: between the bricks of a wall, under what lies, on what stands in on=."""
    self.right()
    a, _ = _one_behind_another([self])
    a["mat"] = np.full(len(self.f), _open(self), np.uint32)
    return _without(self, _job("shown", [{k: a[k] for k in ("v", "f", "mat")}] + ([{x: y for x, y in _one_behind_another(_several_of(on, "on"))[0].items() if x in "vf"}] if len(on) else []), mats=["closed", "open"])["arrays"]["shown"].reshape(-1).astype(bool))


Mesh.broken, Mesh.outside = broken, outside
