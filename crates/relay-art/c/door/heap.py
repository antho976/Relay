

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


def _boneless(who, meshes):
    for m in meshes:
        if m.bones is not None or m.shapes:
            _shown({"wrong": [f"{who}: {', '.join(m.mats)} has bones or shapes, and what comes has none: it lies as it stands now, m.posed({{..}}) before it else. Fix: rig() after it"]})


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
    _boneless("heap()", pieces)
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
        o.bones, o.joints, o.weights, o.clips, o.lent = m.bones, m.joints[used], m.weights[used], dict(m.clips), dict(m.lent)
    o.shapes = {n: np.asarray(x)[..., used, :] for n, x in m.shapes.items()}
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
    _boneless("broken()", parts)

    def places(x):
        return None if x is None else [[float(c) for c in p] for p in ([x] if np.ndim(x[0]) == 0 else x)]
    a, names = _one_behind_another(parts, "uv")
    names += [n for n in dict.fromkeys((mat, mortar)) if n and n not in names]
    on = [] if on is None else _several_of(on, "on")
    r = _job("broken", [a] + ([{x: y for x, y in _one_behind_another(on)[0].items() if x in "vf"}] if on else []), stuff=of, along=places(along), at=places(at), keep=places(keep), out=places(out), bite=bite, much=much, band=band, brick=None if brick is None else [[float(brick[0]), float(brick[2]), float(brick[1])]], joint=joint,
             mats=names, slot=names.index(mat), mortar=bool(mortar), mortar_slot=names.index(mortar) if mortar else 0, most=most, seed=seed)["arrays"]
    if (line := along if along is not None else at) is not None:
        # Nothing of it reached. Where one line is asked of four walls that may be so: told at the end, if it broke none.
        p, v = np.asarray(places(line), np.float64), np.concatenate([m.v for m in parts])
        p = np.concatenate([p[:-1] + (p[1:] - p[:-1]) * t for t in np.linspace(0, 1, 65)]) if along is not None else p
        off = np.linalg.norm(np.maximum(np.maximum(v.min(0) - p, p - v.max(0)), 0), axis=1).min()
        key, what = ("broken", repr(places(line))), "along=" if along is not None else "at="
        if r["fell"].any() or (r.get("is", np.zeros(1)) == 1).any() or not off > 0:
            _misses[key] = True
        elif _misses.get(key) is not True:
            _misses.setdefault(key, f"broken{f' at {at_}' if (at_ := _whence()[1]) else ''}: nothing fell: {what} goes by it, {off:.3g} m off at the nearest. Fix: {what} over the thing itself, which lies from {v.min(0).round(3).tolist()} to {v.max(0).round(3).tolist()}, metres")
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
    o = _without(self, _job("shown", [{k: a[k] for k in ("v", "f", "mat")}] + ([{x: y for x, y in _one_behind_another(_several_of(on, "on"))[0].items() if x in "vf"}] if len(on) else []), mats=["closed", "open"])["arrays"]["shown"].reshape(-1).astype(bool))
    o.hulls, o.sockets = list(self.hulls), dict(self.sockets)              # it is the same thing still
    if "unhulled" not in vars(self):
        vars(o).pop("unhulled", None)
    return o


Mesh.broken, Mesh.outside = broken, outside
