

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
    r = _job("heap", [a] + ([{x: y for x, y in _one_behind_another(on)[0].items() if x in "vf"}] if on else []), n=n, sizes=[[float(x) for x in s] for s in size], at=at, core=bool(core), cover=cover, steep=steep, stuff=of, tris=None if tris is None else tris * 1.1, cost=[min(len(p.f), max(12, len(p.f) * .3)) for p in pieces], seed=seed, mats=names)
    o = Heap(pieces, pieces, np.zeros(len(r["arrays"]["of"]), np.int64), r)
    o.told = {x: r[x] for x in ("in_core", "lost", "rocking") if x in r}
    if o.core is not None and len(o.core.f) > 400:       # a smooth thing, and mostly covered
        o.core = o.core.fewer(tris=max(200, min(len(o.core.f) // 3, tris // 6 if tris else 10**9)))
    shown = o.seen > 0
    if at is not None:
        o.told["hidden"] = int((~shown).sum())
        o._only(shown)
    if tris is not None:
        o._no_more_than(int(tris) - (0 if o.core is None else len(o.core.f)))
    return o


def _only(self, which):
    for k in ("of", "at", "turn", "size", "seen", "_use"):
        setattr(self, k, getattr(self, k)[which])


def _no_more_than(self, tris):
    full = np.array([len(m.f) for m in self.pieces])
    if full[self.of].sum() <= tris:
        return
    used = np.unique(self.of)
    self._light = list(self.pieces)
    for i in used:
        if full[i] > 14:
            self._light[i] = self.pieces[i].fewer(tris=max(12, int(full[i] * .3)))
    light = np.array([len(m.f) for m in self._light])
    order = np.argsort(self.seen * self.size * full[self.of] ** .5, kind="stable")
    saved = np.cumsum((full - light)[self.of[order]])
    need = full[self.of].sum() - tris
    k = min(int(np.searchsorted(saved, need)) + 1, len(order))
    self._use[order[:k]] = 1
    self.told["lighter"] = k
    now = np.where(self._use, light[self.of], full[self.of])
    if now.sum() > tris:
        gone = int(np.searchsorted(np.cumsum(now[order]), now.sum() - tris)) + 1
        keep = np.ones(len(order), bool)
        keep[order[:gone]] = False
        self.told["left_out"] = gone
        self._only(keep)


Heap._only, Heap._no_more_than = _only, _no_more_than


def broken(self, of="brick", along=None, at=None, keep=None, bite=.5, much=None, out=None, brick=None, joint=.01, mat="Broken", mortar=None, most=400, seed=1):
    """A wall, coat, board or pot of yours broken in the manner of of= ("brick", "plaster", "wood", "stone", "glass"): what stands, and [the pieces that fell], each where it was, for
    heap(). along: a line past which it is gone (keep: a place that stays; else the larger side); at: a hole, or [holes] of radius bite; bite: how large the largest bites are.
    brick: (long, high, deep) with the joint, the first course at the wall's foot. A list of single bricks for a wall: a list stands; mortar="Mortar": that between them.
    plaster: much=.3 of it off all over, out=(0, -1, 0) the way it looks, for thin edges and loose plates; the same seed with more much is gone at least where less is."""
    one = isinstance(self, Mesh)
    parts = _several_of(self, "broken()")
    if not parts:
        raise Wrong("broken() is given nothing")

    def places(x):
        return None if x is None else [[float(c) for c in p] for p in ([x] if np.ndim(x[0]) == 0 else x)]
    a, names = _one_behind_another(parts, "uv")
    names += [n for n in dict.fromkeys((mat, mortar)) if n and n not in names]
    r = _job("broken", [a], stuff=of, along=places(along), at=places(at), keep=places(keep), out=places(out), bite=bite, much=much, brick=None if brick is None else [[float(brick[0]), float(brick[2]), float(brick[1])]], joint=joint,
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
        up = [o for o, _, _, fell in pieces if not fell]
        return (_put_together(up) if up else None), [o for o, _, _, fell in pieces if fell]
    stands, lumps = [], {}
    if "is" not in r:
        return [o for o, _, _, fell in pieces if not fell], [o for o, _, _, fell in pieces if fell]
    for m, what, lump, by, turn in zip(parts, r["is"].reshape(-1), r["part_lump"].reshape(-1), r["by"].astype(np.float64), r["turn"].astype(np.float64)):
        if what == 1:
            lumps.setdefault(int(lump), []).append(m)
        elif what == 0:
            if by.any() or turn.any():
                R = _matrix(np.append(turn / 2, 1.) / np.sqrt(1 + (turn ** 2).sum() / 4), (0, 0, 0))[:3, :3]
                mid = (m.v.min(0) + m.v.max(0)) / 2
                m = m.copy(v=((m.v - mid) @ R.T + mid + by).astype(np.float32), n=None if m.n is None else (m.n @ R.T).astype(np.float32))
            stands.append(m)
    for o, _, lump, fell in pieces:
        if fell:
            lumps.setdefault(lump, []).append(o)
        else:
            stands.append(o)
    return stands, [_put_together(lumps[k]) if len(lumps[k]) > 1 else lumps[k][0] for k in sorted(lumps)]


Mesh.broken = broken
