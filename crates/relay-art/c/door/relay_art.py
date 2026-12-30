"""relay-art for your own Python: arrays in, one job, arrays back. `relay-art door relay_art.py` wrote this file; numpy is all it needs.

    import relay_art as ra
    high = ra.Mesh(v, f, c=colours, mat="Bronze")              # metres, Z up, the front to -Y; triangles anticlockwise from outside
    low  = high.fewer(tris=6000).unwrap(2048)                  # any call of a solid is one of a mesh
    maps = low.bake(high, 2048)                                # {"normal", "ao", "color"} as uint8 pictures
    low.write("SM_Bell.glb", {"Bronze": {**maps, "rough": .35, "metal": 1}}, far=[.5, .2], collide="mesh")
    low.check(); picture = low.look(view="3/4")

What is wrong with an array is a relay_art.Wrong that says which row and number.
"""
import json, os, shutil, socket, subprocess, threading, time
import numpy as np

PROGRAM = ""
root = None                 # the folder every path is inside; None: the current one
__all__ = ["Mesh", "Bones", "Wrong", "solid", "cloth", "forge", "world", "tex", "asset", "npz", "ask", "picture"]


class Wrong(ValueError):
    """What cannot be done, and why; .fix is what to do instead, where that is known."""
    def __init__(self, why, fix=None):
        super().__init__(f"{why}. {fix[0].upper()}{fix[1:]}" if fix else why)
        self.fix = fix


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
    """Any call of the program (view, check, query, rig, film, render, build ..), its options as they are there; the answer as a dict."""
    o = {"op": op, "root": os.path.abspath(root or "."), **{k.rstrip("_"): _plain(v) for k, v in options.items()}}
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


_many = 0


def _path(end):
    """A name of a file that is there for one call."""
    global _many
    d = os.path.join(root or ".", _FOLDER)
    if not _many:
        os.makedirs(d, exist_ok=True)
        for n in os.listdir(d):                         # what a program that was killed left
            try:
                if time.time() - os.path.getmtime(os.path.join(d, n)) > 86400:
                    os.unlink(os.path.join(d, n))
            except OSError:
                pass
    _many += 1
    return f"{_FOLDER}/{'SM_' if end == '.glb' else ''}in{os.getpid()}-{threading.get_ident() % 10**6}-{_many}{end}"


def _real(rel):
    return os.path.join(root or ".", rel)


def _gone(files):
    for f in files:
        try:
            os.unlink(_real(f))
        except OSError:
            pass


def _job(do, files, **options):
    """One job of the door: `files` are dicts of arrays. What it answers, its arrays among them."""
    names = []
    try:
        for a in files:
            names.append(_path(".npz"))
            os.makedirs(os.path.dirname(_real(names[-1])), exist_ok=True)
            np.savez(_real(names[-1]), **a)
        a = ask("door", do=do, of=names, **{k: v for k, v in options.items() if v is not None})
        if "out" in a:
            names.append(a["out"])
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
        raise Wrong("a function of yours cannot be handed over: give the points or numbers it makes")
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
        try:
            a = _job("make", [m._arrays() for m in held], say=text if whole else f"a.add({text}, {json.dumps(mat or 'Body')})", whence=bool(keep and held))
        except Wrong as e:
            why, fix = str(e.args[0]), e.fix
            for i, m in reversed(list(enumerate(held))):
                why = why.replace(f"m{i} ", ("the mesh itself " if i == 0 else f"mesh {i + 1} of the call ") if len(held) > 1 else "the mesh ")
            raise Wrong(why[:-len(fix) - 2] if fix and why.endswith(f". {fix[0].upper()}{fix[1:]}") else why, fix) from None
    finally:
        _gone(named)
    g = a["arrays"]
    o = Mesh(g["v"], g["f"], mat=g["mat"].reshape(-1).astype(np.int64), mats=a.get("mats", ["Body"]), _sure=True)
    flat = parts and isinstance(parts[0], str) and parts[0].startswith("cloth.")
    if "uv" in g and (flat or whole or (keep and held and all(m.uv is not None for m in held))):
        o.uv = g["uv"]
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


class Mesh:
    """v (n, 3), f (m, 3); by corner uv (m, 3, 2), v up, and n (m, 3, 3), or one a point; c (n, 3) colours by point, 0..1 or uint8, as a screen has them;
    mat: a name, or a number a triangle into mats. joints, weights (n, 4) and bones: what holds each point. Change the arrays as you like."""
    def __init__(self, v, f, uv=None, n=None, c=None, mat="Body", mats=None, bones=None, joints=None, weights=None, _sure=False):
        self.v, self.f = np.asarray(v), np.asarray(f)
        self.uv, self.n, self.c = (None if x is None else np.asarray(x) for x in (uv, n, c))
        self.mats = [mat] if isinstance(mat, str) else list(mats or [])
        self.mat = np.zeros(len(self.f), np.int64) if isinstance(mat, str) else np.asarray(mat)
        self.bones, self.joints, self.weights = bones, joints, weights
        self.told = {}      # what was said of the last job that made this
        if not _sure:
            self.right()

    def right(self):
        """Raises Wrong at the first array that cannot be: which, where, what number. Every job asks it."""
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
            raise Wrong(f"mat is {self.mat.shape}, and it is ({len(f)},), a number of mats for each triangle, or one name for all")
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
        o = Mesh.__new__(Mesh)
        o.__dict__ = {k: x.copy() if isinstance(x, np.ndarray) else list(x) if isinstance(x, list) else x for k, x in self.__dict__.items()}
        o.told = {}
        o.__dict__.update(new)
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
        base = np.cumsum([0] + [len(m.v) for m in held])
        corners = np.concatenate([m.f + b for m, b in zip(held, base)])[points]
        self.whence = (corners, share)
        if any(m.c is not None for m in held):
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
            for a in range(12):
                for b in range(a):
                    same = (j[:, a] == j[:, b]) & (w[:, b] > 0)
                    w[same, b] += w[same, a]
                    w[same, a] = 0
            best = np.argsort(-w, 1)[:, :4]
            self.joints, self.weights = np.take_along_axis(j, best, 1), np.take_along_axis(w, best, 1)
            self.weights /= np.maximum(self.weights.sum(1, keepdims=True), 1e-9)
            self.bones = one.bones

    def carried(self, x):
        """Numbers at the points of the mesh this was made of (of several: one after another), at the points of this one."""
        corners, share = self.whence
        x = np.asarray(x)
        return np.einsum("nk,nk...->n...", share, x[corners])

    def __getattr__(self, name):
        # Every call a solid has in a recipe is one of a mesh: spec("solids"), spec("modelling"), spec("sculpt").
        if name.startswith("_") or name == "whence":
            raise AttributeError(name)

        def run(*a, **k):
            return _make([self, "." + name, *_args(a, k)], None, True, False)
        run.__name__ = name
        return run

    # ---- jobs of its own
    def unwrap(self, size=1024, margin=None, dense=None):
        """A place in one picture for every triangle: a copy with uv, and piece, which piece of the picture each is in. dense (m,): how many times finer."""
        a = self._arrays()
        if dense is not None:
            a["dense"] = np.broadcast_to(np.asarray(dense, np.float32), (len(self.f),))
        r = _job("unwrap", [a], size=size, margin=margin)
        o = self.copy(uv=r["arrays"]["uv"], piece=r["arrays"]["piece"].reshape(-1).view(np.int32))
        o.told = {k: r[k] for k in ("pieces", "coverage", "stretch", "px_per_m", "overlaps") if k in r}
        return o

    def normals(self, sharp=50):
        """A copy with n, edges sharper than so many degrees left sharp, and with uv also t, tangents (m, 3, 4) as engines make them."""
        r = _job("normals", [self._arrays()], sharp=sharp)["arrays"]
        return self.copy(n=r["n"], t=r.get("t"))

    def bake(self, high=None, size=1024, want=None, cage=None, margin=None, sharp=60):
        """What `high` has, as pictures on this one's uv, (size, size, 3) or (size, size); row 0 is the top, uv v = 1. want, of these:
        normal (green up), color, ao, edge, cavity, thin, proud (each "edge=.004": how far, metres), height (metres out), p, n (where and which way, floats),
        face, mat (numbers of high's, -1 for none), mask. Left out: normal, ao and, if high has c, color. No high: of itself, to paint by your own code."""
        if self.n is None:
            self.n = self.normals(180).n
        of = high if high is not None else self
        want = list(want.replace(",", " ").split() if isinstance(want, str) else want or (["normal"] if high is not None else []) + ["ao"] + (["color"] if of.c is not None else []))
        files = [self._arrays("n", *(() if high is not None else ("mat", "c")))] + ([high._arrays("n", "mat", "c")] if high is not None else [])
        r = _job("bake", files, size=size, want=want, cage=cage, margin=margin, sharp=sharp, mats=max(self.mats, of.mats, key=len))
        o = {k: x[..., 0] if x.ndim == 3 and x.shape[2] == 1 else x for k, x in r["arrays"].items()}
        self.told = {k: r[k] for k in ("missed", "cage", "px_per_m", "stretch", "overlaps") if k in r}
        return o

    def _several(self, r, mats):
        g, o, a, b = r["arrays"], [], 0, 0
        for nv, nf in g["each"]:
            m = Mesh(g["v"][a:a + nv], g["f"][b:b + nf].astype(np.int64) - a, mat=g["mat"].reshape(-1)[b:b + nf].astype(np.int64) if "mat" in g else mats[0], mats=mats, _sure=True)
            m.uv, m.n = (g[k][b:b + nf] if k in g and getattr(self, k) is not None else None for k in ("uv", "n"))
            o.append(m)
            a, b = a + nv, b + nf
        return o

    def far(self, tris=(.5, .2, .05), sharp=50):
        """Sparser versions for far away, on the same uv: a list, by share or number of triangles."""
        return self._several(_job("far", [self._arrays("n", "mat")], tris=[float(x) for x in np.atleast_1d(tris)], mats=self.mats, sharp=sharp), self.mats)

    def collide(self, how="mesh", pieces=8):
        """What an engine collides with, a list of convex meshes: "mesh" its own shape, openings open; "convex" at most so many pieces; "hull" "box" "ball" "capsule"."""
        return self._several(_job("collide", [self._arrays()], how=how, pieces=pieces), ["Collision"])

    def rig(self, at=None, bones=None, hard=None, drop=None, root=None, only=None):
        """A copy with bones, joints and weights: found from its shape, or where at={"knee_l": (x, y, z), "arm": [(..), (..), (..)]} says. spec("bones")."""
        r = _job("bones", [self._arrays("mat")], at=_plain(at), bones=_plain(bones), hard=hard, drop=drop, root=_plain(root), only=only, mats=self.mats)
        g = r["arrays"]
        o = self.copy(bones=Bones(r["names"], g["up"], g["at"], g["turn"]), joints=g["j"].astype(np.int64), weights=g["w"])
        o.told = {"notes": r.get("notes", [])}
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
        "loop": True}}, from how the bones stand; shapes {"smile": (n, 3)}, how far each point goes. The files written, a list."""
        path = os.fspath(path)
        if not path.endswith(".glb"):
            raise Wrong(f"{path} is to end with .glb")
        stem = path[:-4]
        used = [n for i, n in enumerate(self.mats) if (self.mat == i).any()]
        for n in mats or {}:
            if n not in used:
                raise Wrong(f"mats has {n!r}, and no triangle is of it: there is {', '.join(used)}")
        a, says, pics = self._arrays("n", "mat"), "", {}
        for i, n in enumerate(self.mats):
            says += _stuff(n, i, dict((mats or {}).get(n, {})), pics)
        o = {"path": path, "name": os.path.basename(stem), "mats": self.mats, "materials": says or None, "sharp": sharp}
        files = [a, pics]
        if self.bones is not None:
            b = self.bones
            pics.update(up=b.up, at=b.at, turn=b.turn, j=np.asarray(self.joints, np.int64), w=np.asarray(self.weights, np.float32))
            o.update(bones=b.names, clips=list(clips or {}), shapes=list(shapes or {}), clip=[])
            for i, c in enumerate((clips or {}).values()):
                c = c if isinstance(c, dict) else {"turn": c}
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
        for i, m in enumerate(self.far(far) if far is not None and not isinstance(far[0], Mesh) else far or []):
            # The nearest one's pictures serve them all.
            plain = "".join(_stuff(n, k, {x: y for x, y in (mats or {}).get(n, {}).items() if np.ndim(y) < 2}, {}) for k, n in enumerate(m.mats))
            done.append(_job("write", [m._arrays("n", "mat")], path=f"{stem}_LOD{i + 1}.glb", name=o["name"], mats=m.mats, materials=plain or None, sharp=sharp)["path"])
        return done

    def _filed(self, use, mats):
        name = _path(".glb")
        try:
            self.write(name, mats)
            return use(name)
        finally:
            _gone([name])

    def _seen(self, op, mats, options):
        def one(p):
            self.told = a = ask(op, path=p, **options)
            try:
                return picture(a["path"])
            finally:
                _gone(x for x in (a["path"], a.get("preview")) if x)
        return self._filed(one, mats)

    def check(self, mats=None, **options):
        """What is wrong with it as a game's model, worst first, a list of lines; empty when nothing is."""
        def one(p):
            stem = os.path.basename(p)[:-4]
            return {k: [x.replace(stem, "SM_Mesh") if isinstance(x, str) else x for x in v] if isinstance(v, list) else v for k, v in ask("check", path=p, **options).items()}
        self.told = self._filed(one, mats)
        return self.told.get("findings", [])

    def look(self, view=None, mats=None, **options):
        """A quick look, (h, w, 3) uint8: view "front" "3/4" "below" [turn, tilt] or a list; overlay= near= size= as `view` takes them."""
        return self._seen("view", mats, {**({} if view is None else {"from_": view}), **options})

    def render(self, mats=None, **options):
        """A finished picture, path traced: light= floor= camera= size= as `render` takes them; draft=True is soon there."""
        return self._seen("render", mats, options)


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


def _bytes(x, name, vector=False):
    x = np.asarray(x)
    if x.dtype != np.uint8:
        if x.dtype.kind != "f":
            raise Wrong(f"{name} is of {x.dtype}: pictures are uint8, or floats 0 to 1")
        if not np.isfinite(x).all():
            at = _first(~np.isfinite(x))
            raise Wrong(f"{name}[{', '.join(map(str, at))}] is {x[at]}")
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
    if maps and "color" not in maps and "color" in said:
        c = said.pop("color")
        c = [int(c.lstrip("#")[j:j + 2], 16) for j in (0, 2, 4)] if isinstance(c, str) else [round(255 * x) for x in c]
        pics[f"color{i}"] = np.tile(np.uint8(c), (8, 8, 1))
    return "material(%s%s)\n" % (json.dumps(name), "".join(f", {k}={''.join(_words(v))}" for k, v in said.items())) if said else ""


def picture(path):
    """A .png as an array, (h, w, 3 or 4) uint8."""
    x = ask("door", do="pixels", of=[path])
    try:
        with np.load(_real(x["out"])) as z:
            return z["pixels"]
    finally:
        _gone([x["out"]])
