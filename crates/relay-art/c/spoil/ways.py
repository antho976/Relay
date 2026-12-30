"""The ways to spoil a sound model that agents have by mistake. Each: ready(g) -> what is done to the sound one too (or None), harm(g, x) -> where it is
(places in metres, Z up; words that name the part), or None where this model has not what the harm needs. numpy and Pillow, no more."""
import copy
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from glb import areas, pieces_of, ways, node_matrix, Glb

def zup(p): return [round(float(p[0]), 4), round(float(-p[2]), 4), round(float(p[1]), 4)]
def told(p, *words):
    """`p`: a place, or all the places of what was harmed."""
    p = np.atleast_2d(p)
    return {"at": [zup(x) for x in p[:: max(1, len(p) // 40)]], "of": [w for w in words if w]}
def big_of(g): lo, hi = g.box(); return float((hi - lo).max())
def mat_name(g, i): return g.doc["materials"][i].get("name", "") if i is not None else ""

# ---- choosing
def loose(g):
    """Every loose piece: its prim, its faces, its area, its box."""
    if hasattr(g, "_loose"): return g._loose
    big, o = big_of(g), []
    for q in g.prims:
        p, _ = pieces_of(q.at, q.tris, max(1e-5 * big, 1e-6))
        a = areas(q.at, q.tris)
        s = np.bincount(p, a)
        order = np.argsort(p, kind="stable")
        ends = np.cumsum(np.bincount(p))
        for k in np.argsort(-s)[:60]:
            f = order[ends[k] - np.bincount(p)[k]:ends[k]]
            c = q.at[q.tris[f].ravel()]
            o.append({"q": q, "f": f, "area": float(s[k]), "lo": c.min(0), "hi": c.max(0), "n": len(f)})
    g._loose = sorted(o, key=lambda x: -x["area"])
    return g._loose
def whole(g): return sum(float(areas(q.at, q.tris).sum()) for q in g.prims)
def part_of(g, twin=False):
    """A piece that is seen and is not the body; `twin`: one that has another just like it, and that one."""
    l, all_ = loose(g), whole(g)
    if any(q.skin is not None for q in g.prims): return None
    body = l[0]
    for x in l:
        if x is body or not 0.003 * all_ < x["area"] < 0.3 * all_: continue
        if not twin: return x
        for y in l:
            if y is not x and y["n"] == x["n"] and abs(y["area"] / x["area"] - 1) < 5e-3 and np.linalg.norm((y["lo"] + y["hi"] - x["lo"] - x["hi"]) / 2) > 0.5 * np.linalg.norm(x["hi"] - x["lo"]) * .5: return x
    return None
def free(g, x):
    """Its corners' points, which nothing else then has."""
    q = x["q"]
    if not q.dirty: g.split(q)
    return (x["f"][:, None] * 3 + np.arange(3)).ravel()
def seen(x): return x["q"].at[x["q"].tris[x["f"]]].mean(1)
def strewn(at, tris, step):
    """Points all over these triangles, no further apart than about so much."""
    a = areas(at, tris)
    n = np.minimum(np.ceil(a / step ** 2).astype(int) + 1, 4000)
    i = np.repeat(np.arange(len(tris)), n)
    r = np.random.default_rng(1).random((len(i), 2))
    r = np.where(r.sum(1, keepdims=True) > 1, 1 - r, r)
    c = at[tris[i]]
    return np.concatenate([c[:, 0] + (c[:, 1] - c[:, 0]) * r[:, :1] + (c[:, 2] - c[:, 0]) * r[:, 1:], at[tris].reshape(-1, 3)])
def mid(x): return (x["lo"] + x["hi"]) / 2
def near(a, b):
    """How far each of a is from the nearest of b."""
    o = np.full(len(a), 1e30)
    for i in range(0, len(b), 2000): o = np.minimum(o, ((a[:, None] - b[None, i:i + 2000]) ** 2).sum(-1).min(1))
    return np.sqrt(o)
def patch(g, share=.004, flat=False):
    """A few faces side by side on the outside, about so much of all."""
    lo, hi = g.box()
    c, best = (lo + hi) / 2, None
    for q in g.prims:
        a, w, m = areas(q.at, q.tris), ways(q.at, q.tris), q.at[q.tris].mean(1)
        s = np.sqrt(a) * np.clip((w * Glb.unit(m - c)).sum(1), 0, 1) * np.linalg.norm(m - c, axis=1) * (w[:, 1] > -.5)
        i = int(np.argmax(s))
        if best is None or s[i] > best[0]: best = (s[i], q, i)
    q, i = best[1], best[2]
    p, t = pieces_of(q.at, q.tris, max(1e-5 * big_of(g), 1e-6))
    a, w, is_, all_ = areas(q.at, q.tris), ways(q.at, q.tris), [i], whole(g)
    pts = set(t[i])
    while a[is_].sum() < share * all_ and len(is_) < 400:
        next_ = [int(k) for k in np.nonzero(np.isin(t, list(pts)).sum(1) >= 2)[0] if k not in is_ and (w[k] @ w[i]) > .5]
        if not next_: break
        for k in next_:
            is_.append(k); pts |= set(t[k])
            if a[is_].sum() >= share * all_: break
    return q, np.array(is_), q.at[q.tris[is_]].mean(1)
def turned(axis, deg):
    k, t = np.array(axis, float), np.radians(deg)
    k /= np.linalg.norm(k)
    x = np.array([[0, -k[2], k[1]], [k[2], 0, -k[0]], [-k[1], k[0], 0]])
    return np.eye(3) + np.sin(t) * x + (1 - np.cos(t)) * x @ x
def every(g, m, by=None):
    """All of it by a matrix, as whoever writes the file wrongly does."""
    top = g.doc["scenes"][g.doc.get("scene", 0)]
    f = np.eye(4); f[:3, :3] = m
    if by is not None: f[:3, 3] = by
    g.doc["nodes"].append({"name": "Root", "matrix": f.T.ravel().tolist(), "children": top["nodes"]})
    top["nodes"] = [len(g.doc["nodes"]) - 1]

# ---- shape
def face_turned(g, x):
    q, f, _ = patch(g)
    g.split(q)
    q.tris[f] = q.tris[f][:, ::-1]
    return told(q.at[q.tris[f].ravel()], q.name)
def hole(g, x):
    q, f, _ = patch(g)
    at = q.at[q.tris[f].ravel()]
    g.keep(q, np.setdiff1d(np.arange(len(q.tris)), f))
    return told(at, q.name)
def in_air(g, x):
    """A small part drawn off from all it touches, by 2 cm (or a twenty fifth of what is much larger or smaller)."""
    if part_of(g) is None: return None
    big, all_ = big_of(g), whole(g)
    much = .02 if .3 < big < 3 else .04 * big
    for p in loose(g)[1:20]:
        if not .002 * all_ < p["area"] < .2 * all_: continue
        q = p["q"]
        rest = np.concatenate([strewn(r.at, np.delete(r.tris, p["f"], 0) if r is q else r.tris, big / 80) for r in g.prims])
        rest = rest[((rest > p["lo"] - 4 * much) & (rest < p["hi"] + 4 * much)).all(1)]
        mine = strewn(q.at, q.tris[p["f"]], big / 60)
        mine, rest = mine[:: len(mine) // 700 + 1], rest[:: len(rest) // 30000 + 1]
        if not len(rest) or near(mine, rest).min() > .3 * much: continue
        for n in (1, 2, 3):
            for k in range(6):
                d = np.zeros(3); d[k // 2] = (1 - k % 2 * 2) * much * n
                if near(mine + d, rest).min() > .8 * much:
                    i = free(g, p)
                    q.at[i] += d
                    return told(seen(p), q.name)
    return None
def through(g, x):
    """Pushed in the way it sticks out, till as much of it is on the other side or within."""
    p = part_of(g, True)
    if not p: return None
    lo, hi = g.box()
    d = (lo + hi) / 2 - mid(p)
    k = int(np.argmax(np.abs(d) / (hi - lo)))
    v = np.zeros(3); v[k] = np.sign(d[k]) * .6 * max((p["hi"] - p["lo"])[k], .05 * (hi - lo)[k])
    i = free(g, p)
    p["q"].at[i] += v
    return told(seen(p), p["q"].name)
def no_thickness(g, x):
    p = part_of(g)
    if not p: return None
    q = p["q"]
    k = int(np.argmin(p["hi"] - p["lo"]))
    w = ways(q.at, q.tris[p["f"]])
    s = 1 if mid(p)[k] >= mid({"lo": g.box()[0], "hi": g.box()[1]})[k] else -1
    f = p["f"][w[:, k] * s < .5]
    if len(f) == len(p["f"]) or not len(f): return None
    at = seen(p)
    g.keep(q, np.setdiff1d(np.arange(len(q.tris)), f))
    return told(at, q.name, mat_name(g, q.mat))
def scale_ten(g, x): every(g, np.eye(3) * 10); return {"at": [], "of": ["scale", "size", "tall"]}
def wrong_up(g, x): every(g, turned((1, 0, 0), 90)); return {"at": [], "of": ["up", "lies", "side", "back"]}
def normals_against(g, x):
    p = part_of(g) or loose(g)[0]
    q = p["q"]
    if q.way is None: return None
    i = free(g, p)
    q.way[i] *= -1
    return told(seen(p), q.name, mat_name(g, q.mat))
def inside_out(g, x):
    p = part_of(g) or loose(g)[0]
    q = p["q"]
    i = free(g, p)
    q.tris[p["f"]] = q.tris[p["f"]][:, ::-1]
    if q.way is not None: q.way[i] *= -1
    return told(seen(p), q.name, mat_name(g, q.mat))
def edges_smeared(g, x):
    """One normal for each place, over hard edges too."""
    done, sharp = False, 0
    for q in g.prims:
        if q.way is None: continue
        _, w = np.unique(np.round(q.at / max(1e-5 * big_of(g), 1e-6)).astype(np.int64), axis=0, return_inverse=True)
        w = w.ravel()
        s = np.zeros((w.max() + 1, 3))
        a, n = areas(q.at, q.tris), ways(q.at, q.tris)
        for k in range(3): np.add.at(s, w[q.tris[:, k]], n * a[:, None])
        new = Glb.unit(s)[w]
        sharp += float((a * ((new[q.tris] * n[:, None]).sum(-1).min(1) < .85)).sum())
        q.way, q.dirty, q.new_way = new, True, True
    return {"at": [], "of": ["normal", "shad", "smooth"]} if sharp > .15 * whole(g) else None
def doubled(g, x):
    p = part_of(g) or loose(g)[0]
    q = p["q"]
    q.tris = np.concatenate([q.tris, q.tris[p["f"]]])
    q.dirty = True
    return told(seen(p), q.name, mat_name(g, q.mat))
def flush(g, x):
    """A plate laid on a side, in the same plane: the two flicker."""
    q, f, at = patch(g, .02)
    w = ways(q.at, q.tris[f[:1]])[0]
    same = f[(ways(q.at, q.tris[f]) @ w) > .999]
    c, r = q.at[q.tris[same]].reshape(-1, 3), big_of(g)
    m = c.mean(0)
    u = Glb.unit(np.cross(w, [0, 1, 0] if abs(w[1]) < .9 else [1, 0, 0]))
    v = np.cross(w, u)
    h = min(np.ptp(c @ u), np.ptp(c @ v)) * .3
    if h < .004 * r or areas(q.at, q.tris[same]).sum() < 6 * h * h: return None
    k = q.at[q.tris[f[0]]].mean(0)
    l = np.array([k - u * h - v * h, k + u * h - v * h, k + u * h + v * h, k - u * h + v * h])
    g.doc.setdefault("materials", []).append({"name": "Sticker", "pbrMetallicRoughness": {"baseColorFactor": [.8, .1, .1, 1], "metallicFactor": 0}, "doubleSided": True})
    g.add("Sticker", l, np.tile(w, (4, 1)), np.array([[0, 0], [1, 0], [1, 1], [0, 1]], float), [[0, 1, 2], [0, 2, 3]], len(g.doc["materials"]) - 1)
    return told(k, q.name, "Sticker")
def crack(g, x):
    """The largest piece cut along a plane and its two halves drawn 1.5 mm apart (or a six hundredth of it)."""
    p = loose(g)[0]
    q, big = p["q"], big_of(g)
    i = free(g, p)
    m = q.at[q.tris[p["f"]]].mean(1)
    k = int(np.argmax(p["hi"] - p["lo"]))
    side = np.repeat(m[:, k] > np.median(m[:, k]), 3)
    if side.all() or not side.any(): return None
    q.at[i[side], k] += max(.0015, big / 600)
    at = m[np.abs(m[:, k] - np.median(m[:, k])) < .1 * np.ptp(m[:, k])]
    return told(at if len(at) else seen(p), q.name)
def spike(g, x):
    p = loose(g)[0]
    q = p["q"]
    _, w = np.unique(np.round(q.at / max(1e-5 * big_of(g), 1e-6)).astype(np.int64), axis=0, return_inverse=True)
    w = w.ravel()
    lo, hi = g.box()
    v = q.tris[p["f"]].ravel()
    d = q.at[v] - (lo + hi) / 2
    i = v[int(np.argmax(np.linalg.norm(d, axis=1) * (q.at[v][:, 1] > lo[1] + .3 * (hi - lo)[1])))]
    q.at[w == w[i]] += Glb.unit(q.at[i] - (lo + hi) / 2) * .15 * big_of(g)
    q.dirty = True
    return told(q.at[i], q.name)
def tilted(g, x):
    if any(q.skin is not None for q in g.prims): return None
    lo, hi = g.box()
    c = np.concatenate([q.at[q.tris.ravel()] for q in g.prims])
    low = c[c[:, 1] < lo[1] + .003 * big_of(g)]
    if np.ptp(low[:, 0]) < .3 * (hi - lo)[0] or np.ptp(low[:, 2]) < .3 * (hi - lo)[2]: return None      # it stands on nothing wide
    r = turned((1, 0, 0), 3)
    every(g, r, [0, lo[1] - (c @ r.T)[:, 1].min(), 0])
    return {"at": [], "of": ["ground", "tilt", "stand"]}
def origin_far(g, x):
    big = big_of(g)
    every(g, np.eye(3), [2.5 * big, 0, 1.5 * big])
    return {"at": [], "of": ["origin", "pivot"]}

# ---- parts to each other
def twin_missing(g, x):
    p = part_of(g, True)
    if not p: return None
    at = seen(p)
    g.keep(p["q"], np.setdiff1d(np.arange(len(p["q"].tris)), p["f"]))
    return told(at, p["q"].name)
def part_turned(g, x):
    p = part_of(g, True)
    if not p: return None
    q, i, was = p["q"], free(g, p), seen(p)
    s = p["hi"] - p["lo"]
    # About the way in which it is most the same, a turn is seen by nobody: about another.
    r = turned(np.eye(3)[int(np.argsort(s)[1])], 25)
    q.at[i] = (q.at[i] - mid(p)) @ r.T + mid(p)
    if q.way is not None: q.way[i] = q.way[i] @ r.T
    return told(seen(p), q.name)
def part_larger(g, x):
    p = part_of(g, True)
    if not p: return None
    i = free(g, p)
    p["q"].at[i] = (p["q"].at[i] - mid(p)) * 1.35 + mid(p)
    return told(seen(p), p["q"].name)

# ---- pictures
def painted(g, what="color", tiled=False):
    """The stuff with that picture that covers most."""
    l = {}
    for q in g.prims:
        if q.mat is not None and what in g.slots(q.mat) and q.uv is not None and (tiled or np.ptp(q.uv, axis=0).max() < 1.5): l[q.mat] = l.get(q.mat, 0) + float(areas(q.at, q.tris).sum())
    return max(l, key=l.get) if l else None
def green_down(g, x):
    m = painted(g, "normal", True)
    if m is None: return None
    p = g.picture(m, "normal"); p[..., 1] = 255 - p[..., 1]
    if np.abs(p[..., :2].astype(int) - 127).mean() < 1.5: return None                                     # it does next to nothing
    g.set_picture(m, "normal", p)
    return {"at": [], "of": [mat_name(g, m), "green"]}
def rough_one(g, x):
    m = painted(g, "rough", True)
    if m is None: return None
    p = g.picture(m, "rough")
    if p[..., 1].std() < 8: return None
    p[..., 1] = 128
    g.set_picture(m, "rough", p)
    return {"at": [], "of": [mat_name(g, m), "rough"]}
def drawn(g, m, px, of, value, wide=2):
    """`value(q, faces)`: a number for each face, drawn into a picture of one number a pixel."""
    im = Image.new("F", (px.shape[1], px.shape[0]), of)
    d = ImageDraw.Draw(im)
    for q in g.prims:
        if q.mat != m or q.uv is None: continue
        uv = g.lay(m, q.uv) * [px.shape[1], px.shape[0]]
        v = value(q)
        for t in np.nonzero(np.isfinite(v))[0]: d.polygon([tuple(c) for c in uv[q.tris[t]]], fill=float(v[t]), outline=float(v[t]), width=wide)
    return np.asarray(im)
def light_painted(g, x):
    m = painted(g)
    if m is None: return None
    p, l = g.picture(m, "color"), Glb.unit(np.array([.4, .8, .45]))
    s = drawn(g, m, p, 1., lambda q: .25 + .75 * np.clip((q.way[q.tris].mean(1) if q.way is not None else ways(q.at, q.tris)) @ l, 0, 1))
    g.set_picture(m, "color", np.concatenate([p[..., :3] * s[..., None], p[..., 3:]], 2))
    return {"at": [], "of": [mat_name(g, m), "light"]}
def charts(g, m):
    """Of a stuff's own prims, the pieces of its picture: (prim, faces, area), the largest first."""
    o = []
    for q in g.prims:
        if q.mat != m or q.uv is None: continue
        key = np.concatenate([np.round(q.uv * 16384), np.round(q.at / max(1e-5 * big_of(g), 1e-6))], 1).astype(np.int64)
        _, w = np.unique(key, axis=0, return_inverse=True)
        p, _ = pieces_of(np.stack([w.ravel()] * 3, 1).astype(float), q.tris, 1)
        a = areas(q.at, q.tris)
        s = np.bincount(p, a)
        for k in np.argsort(-s)[:40]: o.append((q, np.nonzero(p == k)[0], float(s[k])))
    return sorted(o, key=lambda c: -c[2])
def some_chart(g, m, most=.35, least=.01):
    l = charts(g, m)
    all_ = whole(g)
    for q, f, a in l:
        if least * all_ < a < most * all_: return q, f
    return (l[0][0], l[0][1]) if l else None
def stretched(g, x):
    m = painted(g)
    c = some_chart(g, m) if m is not None else None
    if not c: return None
    q, f = c
    at = q.at[q.tris[f]].mean(1)
    g.split(q)
    i = (f[:, None] * 3 + np.arange(3)).ravel()
    u = q.uv[i]
    q.uv[i, 0] = (u[:, 0] - u[:, 0].mean()) * .2 + u[:, 0].mean()
    return told(at, q.name, mat_name(g, m))
def texels_small(g, x):
    m = painted(g)
    c = some_chart(g, m) if m is not None else None
    if not c: return None
    q, f = c
    at = q.at[q.tris[f]].mean(1)
    g.split(q)
    i = (f[:, None] * 3 + np.arange(3)).ravel()
    q.uv[i] = (q.uv[i] - q.uv[i].mean(0)) * .125 + q.uv[i].mean(0)
    return told(at, q.name, mat_name(g, m))
def seam_shows(g, x):
    """One piece of the picture painted a good deal darker and warmer than those it meets."""
    m = painted(g)
    if m is None: return None
    big = max(1e-5 * big_of(g), 1e-6)
    l = charts(g, m)
    if len(l) < 2: return None
    # One that goes on over its rim without an edge: there the change of colour is seen.
    best = None
    for q, f, a in l[:12]:
        w = {}
        for r, h, _ in l:
            if r is q and h is f or r.way is None: continue
        if q.way is None: return None
        key = np.round(q.at / big).astype(np.int64)
        mine = {tuple(k): n for k, n in zip(key[q.tris[f]].reshape(-1, 3), q.way[q.tris[f]].reshape(-1, 3))}
        others = np.setdiff1d(np.arange(len(q.tris)), f)
        n = sum(1 for k, v in zip(map(tuple, key[q.tris[others]].reshape(-1, 3)), q.way[q.tris[others]].reshape(-1, 3)) if k in mine and mine[k] @ v > .97)
        if n >= 6 and (best is None or a * min(n, 50) > best[0]): best = (a * min(n, 50), q, f)
    if not best: return None
    q, f = best[1], best[2]
    p = g.picture(m, "color")
    v = np.full(len(q.tris), np.nan); v[f] = 1.
    s = drawn(g, m, p, 0., lambda r: v if r is q else np.full(len(r.tris), np.nan), 3)[..., None]
    g.set_picture(m, "color", np.concatenate([p[..., :3] * (1 - s * [.3, .42, .5]), p[..., 3:]], 2))
    return told(q.at[q.tris[f]].mean(1), q.name, mat_name(g, m), "seam")
def label(g):
    """A plate with words, on its front."""
    if any(q.skin is not None for q in g.prims): return None
    lo, hi = g.box()
    im = Image.new("RGB", (512, 128), (212, 205, 188))
    ImageDraw.Draw(im).text((24, 18), "FRAGILE 27", fill=(30, 26, 24), font=ImageFont.load_default(76))
    s = .3 * (hi - lo)[0]
    c = [(lo + hi)[0] / 2, (lo + hi)[1] / 2, hi[2] + .003 * big_of(g)]
    t = g.new_picture(np.asarray(im))
    g.doc["materials"].append({"name": "Label", "pbrMetallicRoughness": {"baseColorTexture": {"index": t}, "metallicFactor": 0, "roughnessFactor": .7}})
    at = np.array([[c[0] - s, c[1] - s / 4, c[2]], [c[0] + s, c[1] - s / 4, c[2]], [c[0] + s, c[1] + s / 4, c[2]], [c[0] - s, c[1] + s / 4, c[2]]])
    uv = np.array([[0, 1], [1, 1], [1, 0], [0, 0]], float)
    n = g.add("Label", at, np.tile([0, 0, 1.], (4, 1)), uv, [[0, 1, 2], [0, 2, 3]], len(g.doc["materials"]) - 1)
    return n, at, uv
def letters_mirrored(g, x):
    if x is None:
        if g.name != "SM_Sign": return None
    n, at, uv = x
    g.doc["meshes"][g.doc["nodes"][n]["mesh"]]["primitives"][0]["attributes"]["TEXCOORD_0"] = g.put(uv * [-1, 1] + [1, 0])
    return told(at.mean(0), "Label")
def uv_missing(g, x):
    m = painted(g, tiled=True)
    if m is None: return None
    q = max((q for q in g.prims if q.mat == m), key=lambda q: float(areas(q.at, q.tris).sum()))
    q.uv, q.dirty = None, True
    return told(q.at[q.tris].mean(1), q.name, mat_name(g, m))
def uv_over(g, x):
    m = painted(g)
    if m is None: return None
    l = charts(g, m)
    if len(l) < 2: return None
    (r, h, _), (q, f, _) = l[0], l[1]
    at, to = q.at[q.tris[f]].mean(1), r.uv[r.tris[h]].reshape(-1, 2).mean(0)
    g.split(q)
    i = (f[:, None] * 3 + np.arange(3)).ravel()
    q.uv[i] += to - q.uv[i].mean(0)
    return told(at, q.name, mat_name(g, m))
def channels_swapped(g, x):
    m = painted(g, "rough", True)
    if m is None: return None
    p = g.picture(m, "rough")
    if np.abs(p[..., 1].astype(int) - p[..., 2]).mean() < 25: return None
    g.set_picture(m, "rough", p[..., [0, 2, 1]])
    return {"at": [], "of": [mat_name(g, m), "metal", "rough"]}
def metal_unsaid(g, x):
    m = painted(g, tiled=True)
    if m is None: return None
    b = g.doc["materials"][m]["pbrMetallicRoughness"]
    if "metallicRoughnessTexture" in b and g.picture(m, "rough")[..., 2].mean() > 150: return None        # it is metal
    for k in ("metallicRoughnessTexture", "metallicFactor", "roughnessFactor"): b.pop(k, None)
    return {"at": [], "of": [mat_name(g, m), "metal"]}
def normal_as_colour(g, x):
    m = painted(g, "normal", True)
    if m is None: return None
    p = g.picture(m, "normal") / 255.
    g.set_picture(m, "normal", 255 * np.where(p < .0031308, 12.92 * p, 1.055 * np.maximum(p, 1e-9) ** (1 / 2.4) - .055))
    return {"at": [], "of": [mat_name(g, m), "normal"]}
def weed(g):
    """Two crossed cards with leaves cut out of a picture, at its foot."""
    lo, hi = g.box()
    im = Image.new("RGBA", (256, 256), (60, 84, 34, 0))
    d = ImageDraw.Draw(im)
    for k in range(-5, 6): d.polygon([(128 + k * 6 - 5, 255), (128 + k * 6 + 5, 255), (128 + k * 21, 20 + abs(k) * 17)], fill=(70 + 6 * abs(k), 100, 40, 255))
    g.doc.setdefault("materials", []).append({"name": "Weed", "alphaMode": "MASK", "doubleSided": True, "pbrMetallicRoughness": {"baseColorTexture": {"index": g.new_picture(np.asarray(im))}, "metallicFactor": 0, "roughnessFactor": .8}})
    s, c = .16 * big_of(g), np.array([hi[0] * 1.02, lo[1], hi[2]])
    for k in range(2):
        u = np.array([1., 0, 0]) if k else np.array([0, 0, 1.])
        at = np.array([c - u * s, c + u * s, c + u * s + [0, 2 * s, 0], c - u * s + [0, 2 * s, 0]])
        g.add(f"Weed_{k}", at, np.tile([0, 1., 0], (4, 1)), np.array([[0, 1], [1, 1], [1, 0], [0, 0]], float), [[0, 1, 2], [0, 2, 3]], len(g.doc["materials"]) - 1)
    return len(g.doc["materials"]) - 1
def cut_lost(g, x): g.doc["materials"][x].pop("alphaMode"); return {"at": [], "of": ["Weed"]}
def blend_needless(g, x):
    m = painted(g, tiled=True)
    if m is None: return None
    if g.picture(m, "color")[..., 3].min() < 250: return None
    g.doc["materials"][m]["alphaMode"] = "BLEND"
    return {"at": [], "of": [mat_name(g, m)]}
def glow_all(g, x):
    m = painted(g, tiled=True)
    if m is None: return None
    g.doc["materials"][m].pop("emissiveTexture", None)
    g.doc["materials"][m]["emissiveFactor"] = [1, 1, 1]
    return {"at": [], "of": [mat_name(g, m), "glow"]}

# ---- files and names
def picture_missing(g, x):
    m = painted(g, tiled=True)
    if m is None: return None
    i = g.doc["images"][g.image_of(g.slots(m)["color"])]
    i.pop("bufferView"); i.pop("mimeType", None); i["uri"] = "textures/base_color.png"
    return {"at": [], "of": ["base_color.png"]}
def names_left(g, x):
    for k, n in enumerate(n for n in g.doc["nodes"] if "mesh" in n and not str(n.get("name", "")).startswith("UCX_")): n["name"] = "Cube.%03d" % k
    for k, n in enumerate(g.doc.get("materials", [])): n["name"] = "Material"
    return {"at": [], "of": ["Cube", "Material"]}
def far_ready(g, less=None):
    """A far version (MSFT_lod): its points moved together in cells of a fortieth, `less` left out."""
    if any(q.skin is not None for q in g.prims): return None
    cell, prims, away = big_of(g) / 60, [], 0
    for q in g.prims:
        f = np.arange(len(q.tris))
        if less is not None and q is less["q"]: f = np.setdiff1d(f, less["f"])
        t = q.tris[f]
        k = np.round(q.at / cell).astype(np.int64)
        _, first, w = np.unique(k, axis=0, return_index=True, return_inverse=True)
        w = w.ravel()
        t = first[w[t]]
        t = t[(t[:, 0] != t[:, 1]) & (t[:, 1] != t[:, 2]) & (t[:, 0] != t[:, 2])]
        if not len(t): continue
        b = {"POSITION": g.put(q.at)}
        if q.way is not None: b["NORMAL"] = g.put(q.way)
        if q.uv is not None: b[f"TEXCOORD_{q.uvset}"] = g.put(q.uv)
        p = {"attributes": b, "indices": g.put(t.ravel(), np.uint32)}
        if q.mat is not None: p["material"] = q.mat
        prims.append(p)
    g.doc["meshes"].append({"name": "Far", "primitives": prims})
    g.doc["nodes"].append({"name": g.name + "_LOD1", "mesh": len(g.doc["meshes"]) - 1})
    top = g.doc["scenes"][g.doc.get("scene", 0)]["nodes"]
    n = next(i for i in top if not str(g.doc["nodes"][i].get("name", "")).startswith("UCX_"))
    g.doc["nodes"][n].setdefault("extensions", {})["MSFT_lod"] = {"ids": [len(g.doc["nodes"]) - 1]}
    if "MSFT_lod" not in g.doc.setdefault("extensionsUsed", []): g.doc["extensionsUsed"].append("MSFT_lod")
    return len(g.doc["nodes"]) - 1
def far_lost(g, x):
    p = part_of(g)
    if not p or x is None: return None
    g.doc["nodes"].pop(); g.doc["meshes"].pop()
    far_ready(g, p)
    return told(seen(p), p["q"].name, "LOD1", "far")
def hull_shuts(g, x):
    """One convex box in place of those that leave the way through open."""
    u = [i for i, n in enumerate(g.doc["nodes"]) if str(n.get("name", "")).startswith("UCX_")]
    if len(u) < 2: return None
    lo, hi = g.box()
    top = g.doc["scenes"][g.doc.get("scene", 0)]
    top["nodes"] = [i for i in top["nodes"] if i not in u]
    c = np.array([[(lo, hi)[k & 1][0], (lo, hi)[k >> 1 & 1][1], (lo, hi)[k >> 2 & 1][2]] for k in range(8)])
    t = [[0, 2, 1], [1, 2, 3], [4, 5, 6], [5, 7, 6], [0, 1, 4], [1, 5, 4], [2, 6, 3], [3, 6, 7], [0, 4, 2], [2, 4, 6], [1, 3, 5], [3, 7, 5]]
    g.add("UCX_" + g.name + "_00", c, Glb.unit(c - (lo + hi) / 2), None, t, None)
    return told((lo + hi) / 2 * [1, .8, 1], "UCX", "bumps into")

# ---- bones and clips
def skinned(g): return next((q for q in g.prims if q.skin is not None), None)
def bones_of(g):
    s = g.doc["skins"][skinned(g).skin]
    up = {c: i for i, n in enumerate(g.doc["nodes"]) for c in n.get("children", [])}
    return s["joints"], up
def keys(g, node, what, clip=0):
    for c in g.doc["animations"][clip]["channels"]:
        if c["target"].get("node") == node and c["target"]["path"] == what: return g.doc["animations"][clip]["samplers"][c["sampler"]]
def qmul(a, b):
    ax, ay, az, aw = np.moveaxis(np.asarray(a, float), -1, 0); bx, by, bz, bw = np.moveaxis(np.asarray(b, float), -1, 0)
    return np.stack([aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz], -1)
def busiest(g, clip=0):
    """The bone inside a limb that turns most: it has one above it and one below, and holds skin."""
    if not skinned(g) or not g.doc.get("animations"): return None
    j, up = bones_of(g)
    held = np.zeros(len(j))
    for q in g.prims:
        if q.skin is not None: np.add.at(held, q.bones.ravel(), q.by.ravel())
    best = None
    for k, n in enumerate(j):
        s = keys(g, n, "rotation", clip)
        if not s or held[k] < .01 * held.sum() or not any(c in j for c in g.doc["nodes"][n].get("children", [])) or up.get(n) not in j: continue
        r = g.numbers(s["output"]).astype(float)
        much = float(np.degrees(2 * np.arccos(np.clip(np.abs((r * r[:1]).sum(1)), 0, 1))).max())
        if best is None or much > best[0]: best = (much, k, n)
    return best
def bone_name(g, n): return g.doc["nodes"][n].get("name", "")
def weights_none(g, x):
    q = skinned(g)
    if not q: return None
    c = q.at[int(np.argmax(q.at[:, 1]))]
    n = max(8, len(q.at) // 80)
    i = np.argsort(((q.at - c) ** 2).sum(1))[:n]
    q.by[i], q.dirty = 0, True
    return told(q.at[i], q.name, "weight", "no bone")
def weights_wrong(g, x):
    """A palm's worth of one limb's skin hangs on the other end of the body."""
    q, b = skinned(g), busiest(g)
    if not q or not b: return None
    j, _ = bones_of(g)
    of = np.array([q.at[(q.bones[np.arange(len(q.at)), q.by.argmax(1)] == k)].mean(0) if (q.bones[np.arange(len(q.at)), q.by.argmax(1)] == k).any() else [np.nan] * 3 for k in range(len(j))])
    mine = np.nonzero(q.bones[np.arange(len(q.at)), q.by.argmax(1)] == b[1])[0]
    if not len(mine): return None
    d = np.linalg.norm(of - of[b[1]], axis=1)
    far = int(np.nanargmax(np.where([keys(g, n, "rotation") is not None for n in j], d, np.nan)))
    c = q.at[mine[len(mine) // 2]]
    i = mine[np.argsort(((q.at[mine] - c) ** 2).sum(1))[:max(4, len(mine) // 6)]]
    # All that lie together go together.
    q.bones[i], q.by[i], q.dirty = far, [1, 0, 0, 0], True
    return told(q.at[i].mean(0), q.name, bone_name(g, j[far]), bone_name(g, b[2]))
def joint_off(g, x):
    """A knee a third of its own length off: the skin as it was, bent about a place it has no joint at."""
    b = busiest(g)
    if not b: return None
    j, up = bones_of(g)
    n = b[2]
    big = big_of(g)
    s = g.doc["skins"][skinned(g).skin]
    at = g.world[n][:3, 3]
    d = np.array([0, 0, .09 * big])                                              # to its front, out of the limb
    turn = np.linalg.inv(g.world[up[n]][:3, :3]) @ d
    def shift(node, by):
        nd = g.doc["nodes"][node]
        if "matrix" in nd: m = np.array(nd["matrix"], float); m[12:15] += by; nd["matrix"] = m.tolist()
        else: nd["translation"] = (np.array(nd.get("translation", [0, 0, 0]), float) + by).tolist()
        for a in range(len(g.doc.get("animations", []))):
            k = keys(g, node, "translation", a)
            if k: k["output"] = g.put(g.numbers(k["output"]) + by)
    shift(n, turn)
    back = np.linalg.inv(g.world[n][:3, :3]) @ -d
    for c in g.doc["nodes"][n].get("children", []): shift(c, back)
    ib = g.numbers(s["inverseBindMatrices"]).astype(float).reshape(-1, 4, 4).transpose(0, 2, 1)
    m = np.eye(4); m[:3, 3] = back
    ib[b[1]] = m @ ib[b[1]]
    s["inverseBindMatrices"] = g.put(ib.transpose(0, 2, 1).reshape(-1, 16))
    return told(at, bone_name(g, n))
def root_of(g):
    """The node that carries all of it about: the highest bone whose place has keys."""
    j, up = bones_of(g)
    for n in j:
        if keys(g, n, "translation"): return n
def clip_name(g, k=0): return g.doc["animations"][k].get("name", "")
def slides(g, x):
    if not skinned(g) or not g.doc.get("animations"): return None
    n = root_of(g)
    if n is None: return None
    s = keys(g, n, "translation")
    p = g.numbers(s["output"]).astype(float)
    far = p[-1] - p[0]
    t = np.linspace(0, 1, len(p))[:, None]
    j, up = bones_of(g)
    big = big_of(g)
    if np.linalg.norm(far) > .2 * np.ptp(p, axis=0).max() and np.linalg.norm(far) > 1e-6: p -= far * t * .45
    else: p += np.linalg.inv(g.world[up[n]][:3, :3] if n in up else np.eye(3)) @ np.array([.35 * big, 0, 0]) * t
    s["output"] = g.put(p)
    return {"at": [], "of": ["slid", clip_name(g)]}
def pops(g, x):
    b = busiest(g)
    if not b: return None
    s = keys(g, b[2], "rotation")
    r = g.numbers(s["output"]).astype(float)
    k = len(r) // 2
    if len(r) < 5: return None
    a = np.radians(50) / 2
    r[k] = qmul(r[k], [0, np.sin(a) * .6, np.sin(a) * .8, np.cos(a)])
    s["output"] = g.put(r)
    return {"at": [], "of": [bone_name(g, b[2])], "when": float(g.numbers(s["input"])[k])}
def loop_open(g, x):
    b = busiest(g)
    if not b: return None
    s = keys(g, b[2], "rotation")
    r = g.numbers(s["output"]).astype(float)
    # Only what comes round is spoiled so.
    if len(r) < 8 or abs((r[0] * r[-1]).sum()) < np.cos(np.radians(4) / 2): return None
    n = max(3, len(r) // 2)
    for i in range(n):
        a = np.radians(35) / 2 * (i + 1) / n
        r[len(r) - n + i] = qmul(r[len(r) - n + i], [np.sin(a) * .7, 0, np.sin(a) * .714, np.cos(a)])
    s["output"] = g.put(r)
    return {"at": [], "of": [bone_name(g, b[2]), "loop"]}
def limb_still(g, x):
    b = busiest(g)
    if not b: return None
    j, up = bones_of(g)
    top = b[2]
    if up.get(top) in j and keys(g, up[top], "rotation") and up.get(up[top]) in j: top = up[top]
    under, l = [top], [top]
    while l:
        for c in g.doc["nodes"][l.pop()].get("children", []): under.append(c); l.append(c)
    if len(under) > len(j) * .4: under = [b[2]]
    a = g.doc["animations"][0]
    a["channels"] = [c for c in a["channels"] if c["target"].get("node") not in under]
    return {"at": [], "of": [bone_name(g, n) for n in under]}

nothing = lambda g: True
WAYS = [  # name, what of the sound one, the harm, what a player sees, the checks that would tell it
    ("face_turned", nothing, face_turned, "a dark hole one sees through", "turned inside_out against"),
    ("hole", nothing, hole, "a hole", "hole one_sided crack"),
    ("in_air", nothing, in_air, "a part hangs in the air", "in_air odd_one"),
    ("through", nothing, through, "a part sticks through another", "into odd_one in_air"),
    ("no_thickness", nothing, no_thickness, "a plate that is gone from behind", "one_sided hole"),
    ("scale_ten", nothing, scale_ten, "ten times too large", "size scale"),
    ("wrong_up", nothing, wrong_up, "it lies on its back", "up"),
    ("normals_against", nothing, normals_against, "a black part", "against"),
    ("inside_out", nothing, inside_out, "a part seen from within", "inside_out turned"),
    ("edges_smeared", nothing, edges_smeared, "smears of light over flat sides", "smeared"),
    ("doubled", nothing, doubled, "a part flickers", "crowded doubled flicker"),
    ("flush", nothing, flush, "two sides in one plane flicker", "flicker"),
    ("crack", nothing, crack, "light through a crack", "crack hole"),
    ("spike", nothing, spike, "a spike", "spike"),
    ("tilted", nothing, tilted, "it stands askew", "foot tilted"),
    ("origin_far", nothing, origin_far, "it turns about, and is put, somewhere else", "origin pivot root"),
    ("twin_missing", nothing, twin_missing, "one of a pair is gone", "odd_one"),
    ("part_turned", nothing, part_turned, "one of a pair is askew", "odd_one"),
    ("part_larger", nothing, part_larger, "one of a pair is larger", "odd_one"),
    ("green_down", nothing, green_down, "bumps are dents", "normal_green normal_mirrored"),
    ("rough_one", nothing, rough_one, "it all shines alike", "rough_flat"),
    ("light_painted", nothing, light_painted, "light from two sides", "light_painted"),
    ("stretched", nothing, stretched, "a smeared picture", "uv_stretch"),
    ("seam_shows", nothing, seam_shows, "a line where two pieces of picture meet", "seam"),
    ("letters_mirrored", label, letters_mirrored, "words back to front", "letters"),
    ("texels_small", nothing, texels_small, "one part is blurred", "texels_uneven uv_overlap"),
    ("uv_missing", nothing, uv_missing, "one colour in place of a picture", "uv"),
    ("uv_over", nothing, uv_over, "another part's paint on it", "uv_overlap"),
    ("channels_swapped", nothing, channels_swapped, "wood shines as metal", "metal_half channels metal_rough"),
    ("metal_unsaid", nothing, metal_unsaid, "it is all dark metal", "metal_unsaid"),
    ("normal_as_colour", nothing, normal_as_colour, "light from one side, all over", "normal_broken normal_odd"),
    ("cut_lost", weed, cut_lost, "leaves are squares", "cut_lost"),
    ("blend_needless", nothing, blend_needless, "its back shows through its front", "blend"),
    ("glow_all", nothing, glow_all, "it is white in the dark", "glow_all"),
    ("picture_missing", nothing, picture_missing, "no picture", "picture error"),
    ("names_left", nothing, names_left, "nothing", "name names"),
    ("far_lost", far_ready, far_lost, "the handle goes as one walks away", "lod_lost"),
    ("hull_shuts", nothing, hull_shuts, "one bumps into an open door", "collision"),
    ("weights_none", nothing, weights_none, "skin stays behind", "weights torn"),
    ("weights_wrong", nothing, weights_wrong, "skin drawn over the body", "weights torn"),
    ("joint_off", nothing, joint_off, "a knee bends beside the leg", "joint torn sides"),
    ("slides", nothing, slides, "feet slide", "slide feet drift"),
    ("pops", nothing, pops, "a limb jerks", "jump pop"),
    ("loop_open", nothing, loop_open, "it jerks each time round", "loop"),
    ("limb_still", nothing, limb_still, "one leg does not move", "still limb"),
]
