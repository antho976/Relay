#!/usr/bin/env python3
"""last.py <work folder> [subject ..]: a third set, made without the tool: shapes, layout and paint are all of this file (numpy, PIL).
`tune.py run last <work folder>` counts it. It was written after the numbers of `eye` were set, so it is the honest count; what was changed since is said in c/cloud/62.md."""
import io, json, os, struct, sys, zlib
import numpy as np
from PIL import Image
PIX = 1536
def noise(x, y, seed):
    xi, yi = np.floor(x).astype(np.int64), np.floor(y).astype(np.int64)
    def at(i, j):
        h = (i * 374761393 + j * 668265263 + seed * 1442695041) & 0xffffffff
        h = ((h ^ (h >> 13)) * 1274126177) & 0xffffffff
        return ((h ^ (h >> 16)) & 0xffff) / 65535.
    u, v = x - xi, y - yi
    u, v = u * u * (3 - 2 * u), v * v * (3 - 2 * v)
    return (at(xi, yi) * (1 - u) + at(xi + 1, yi) * u) * (1 - v) + (at(xi, yi + 1) * (1 - u) + at(xi + 1, yi + 1) * u) * v
def many(x, y, seed, n=5, keep=.55):
    o, a, all_ = 0, 1., 0.
    for k in range(n): o, all_, a = o + noise(x * 2 ** k, y * 2 ** k, seed + k * 17) * a, all_ + a, a * keep
    return o / all_
class Model:
    """Pieces of triangles; each face of a piece lies on its own rectangle of the picture, as large there as it is in metres."""
    def __init__(self, seg=36, bevel=True): self.at, self.nor, self.tri, self.uv, self.rects, self.seg, self.bevel, self.piece = [], [], [], [], [], seg, bevel, 0
    def rect(self, w, h, kind, color, along, rims, disc=False): self.rects.append(dict(w=w, h=h, kind=kind, color=color, along=along, rims=rims, disc=disc, piece=self.piece)); return len(self.rects) - 1
    def quad(self, p, uv, r, n=None):
        """Corners anticlockwise from outside; uv in metres on rectangle r."""
        p = np.array(p, float)
        if n is None: k = np.cross(p[1] - p[0], p[2] - p[0]); n = [k / max(np.linalg.norm(k), 1e-12)] * len(p)
        o = len(self.at)
        for a, b, c in zip(p, n, uv): self.at.append(a); self.nor.append(b); self.uv.append((r, *c))
        for k in range(2, len(p)):
            if np.linalg.norm(np.cross(p[k - 1] - p[0], p[k] - p[0])) > 1e-12: self.tri.append((o, o + k - 1, o + k))
    def turned(self, start, rot, at):
        c, s = np.cos(np.radians(rot)), np.sin(np.radians(rot))
        x, y, z = [np.eye(3) for _ in range(3)]
        x[1:, 1:] = [[c[0], -s[0]], [s[0], c[0]]]; y[0, 0], y[0, 2], y[2, 0], y[2, 2] = c[1], s[1], -s[1], c[1]; z[:2, :2] = [[c[2], -s[2]], [s[2], c[2]]]
        m = z @ y @ x
        for k in range(start, len(self.at)): self.at[k], self.nor[k] = m @ self.at[k] + at, m @ self.nor[k]
    def box(self, size, at, kind, color, rot=(0, 0, 0), bev=None, along=None, wob=0., seed=0):
        start, h = len(self.at), np.array(size, float) / 2
        b = min((min(size) * .12 if bev is None else bev), min(size) * .3) if self.bevel else 0.
        long_ = int(np.argmax(size)) if along is None else along
        rs = {}
        for k in range(3):
            i, j = [q for q in range(3) if q != k]
            for s in (-1, 1): rs[k, s] = self.rect(2 * h[i], 2 * h[j], kind, color, 0 if long_ == i else 1 if long_ == j else 0, "nsew")
        r_ = np.random.RandomState(seed + 5)
        off = {c: r_.uniform(-wob, wob, 3) for c in np.ndindex(2, 2, 2)}
        def pt(c, k):  # the corner c of the box as its side k has it: drawn in by the bevel along the two others
            sg = np.array(c) * 2 - 1
            q = h - b; q[k] = h[k]
            return sg * q + off[tuple(c)]
        def on(p, k): i, j = [q for q in range(3) if q != k]; return (p[i] + h[i], p[j] + h[j])
        def out(p, r, k):
            n = np.cross(p[1] - p[0], p[2] - p[0])
            if np.dot(n, sum(p) / len(p)) < 0: p = p[::-1]
            self.quad(p, [on(x, k) for x in p], r)
        for k in range(3):
            i, j = [q for q in range(3) if q != k]
            for s in (0, 1):
                def c(a, d): o = [0, 0, 0]; o[k], o[i], o[j] = s, a, d; return tuple(o)
                out([pt(c(0, 0), k), pt(c(1, 0), k), pt(c(1, 1), k), pt(c(0, 1), k)], rs[k, s * 2 - 1], k)
            if b:
                for a in (0, 1):
                    for d in (0, 1):
                        def c(t): o = [0, 0, 0]; o[k], o[i], o[j] = t, a, d; return tuple(o)
                        out([pt(c(0), i), pt(c(1), i), pt(c(1), j), pt(c(0), j)], rs[i, a * 2 - 1], i)
        if b:
            for c in np.ndindex(2, 2, 2): out([pt(c, 0), pt(c, 1), pt(c, 2)], rs[0, c[0] * 2 - 1], 0)
        self.turned(start, rot, at); self.piece += 1
    def lathe(self, prof, at, kind, color, rot=(0, 0, 0), seg=None, along=1):
        """prof: (radius, height) upwards on the outside; a corner sharper than 40 degrees is drawn as one, and gets a bevel."""
        start, seg, prof = len(self.at), seg or self.seg, [np.array(p, float) for p in prof]
        if self.bevel:
            o = [prof[0]]
            for a, p, q in zip(prof, prof[1:], prof[2:]):
                x, y = a - p, q - p; lx, ly = np.linalg.norm(x), np.linalg.norm(y)
                turn = 180 - np.degrees(np.arccos(np.clip(x @ y / (lx * ly), -1, 1)))
                if turn > 40: d = min(lx, ly, max(r[0] for r in prof) * .25) * .22; o += [p + x / lx * d, p + y / ly * d]
                else: o.append(p)
            prof = o + [prof[-1]]
        ang = np.arange(seg + 1) * 2 * np.pi / seg
        way = [np.array([q[1] - p[1], -(q[0] - p[0])]) / max(np.linalg.norm(q - p), 1e-9) for p, q in zip(prof, prof[1:])]
        k = 0
        while k < len(way):
            flat, end = abs(way[k][1]) > .85, k
            while end + 1 < len(way) and (abs(way[end + 1][1]) > .85) == flat and way[end + 1] @ way[k] > -.2: end += 1
            big = max(prof[i][0] for i in range(k, end + 2)); tall = sum(np.linalg.norm(prof[i + 1] - prof[i]) for i in range(k, end + 1))
            r = self.rect(2 * big, 2 * big, kind, color, 0, "o", True) if flat else self.rect(2 * np.pi * big, tall, kind, color, along, "ns")
            v = 0.
            for i in range(k, end + 1):
                p, q = prof[i], prof[i + 1]; step = np.linalg.norm(q - p)
                def nor(j, t):
                    w = way[i]
                    if 0 <= j < len(way) and way[j] @ w > .77: w = w + way[j]
                    w = w / np.linalg.norm(w); return np.array([w[0] * np.cos(t), w[0] * np.sin(t), w[1]])
                for a, c in zip(ang, ang[1:]):
                    P = [(p, a, i - 1, v), (p, c, i - 1, v), (q, c, i + 1, v + step), (q, a, i + 1, v + step)]
                    pts = [np.array([x[0] * np.cos(t), x[0] * np.sin(t), x[1]]) for x, t, _, _ in P]
                    if p[0] < 1e-9: P, pts = [P[0], P[2], P[3]], [pts[0], pts[2], pts[3]]
                    elif q[0] < 1e-9: P, pts = P[:3], pts[:3]
                    self.quad(pts, [(x[0] + big, x[1] + big) for x in pts] if flat else [(t * big, h) for _, t, _, h in P], r, [nor(j, t) for _, t, j, _ in P])
                v += step
            k = end + 1
        self.turned(start, rot, at); self.piece += 1
    def tube(self, pts, rad, kind, color, seg=None, at=(0, 0, 0)):
        pts, seg = np.array(pts, float), seg or max(self.seg // 2, 8 if self.seg < 14 else 14)
        rad = np.full(len(pts), rad) if np.isscalar(rad) else np.interp(np.linspace(0, 1, len(pts)), np.linspace(0, 1, len(rad)), rad)
        t = np.gradient(pts, axis=0); t /= np.linalg.norm(t, axis=1)[:, None]
        u = np.cross(t[0], [.3, .9, .2]); fr = []
        for x in t: u = u - x * (u @ x); u /= np.linalg.norm(u); fr.append((u, np.cross(x, u)))
        run = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(pts, axis=0), axis=1))]); big = float(rad.max())
        r = self.rect(run[-1], 2 * np.pi * big, kind, color, 0, "")
        def ring(k, a): u, v = fr[k]; n = u * np.cos(a) + v * np.sin(a); return pts[k] + n * rad[k] + np.array(at), n
        for k in range(len(pts) - 1):
            for s in range(seg):
                a, b = s * 2 * np.pi / seg, (s + 1) * 2 * np.pi / seg
                P = [(k, a), (k + 1, a), (k + 1, b), (k, b)][::-1]; X = [ring(*x) for x in P]
                self.quad([x[0] for x in X], [(run[i], c * big) for i, c in P], r, [x[1] for x in X])
        for k, turn in ((0, -1), (len(pts) - 1, 1)):
            e = self.rect(2 * rad[k], 2 * rad[k], kind, color, 0, "o", True); ps = [ring(k, s * 2 * np.pi / seg)[0] for s in range(seg)][::turn]
            u, v = fr[k]; self.quad(ps, [((p - pts[k] - at) @ u + rad[k], (p - pts[k] - at) @ v + rad[k]) for p in ps], e, [t[k] * turn] * seg)
        self.piece += 1
    def layout(self):
        order = sorted(range(len(self.rects)), key=lambda i: -self.rects[i]["h"])
        lo, hi = 1., 1e5
        for _ in range(40):
            d = (lo * hi) ** .5; x = y = row = 0; ok = True
            for i in order:
                r = self.rects[i]; w, h = max(int(r["w"] * d), 2) + 4, max(int(r["h"] * d), 2) + 4
                if x + w > PIX: x, y, row = 0, y + row, 0
                if w > PIX or y + h > PIX: ok = False; break
                r["x"], r["y"], r["d"] = x + 2, y + 2, d; x, row = x + w, max(row, h)
            if ok: lo, best = d, [(r["x"], r["y"]) for r in self.rects]
            else: hi = d
        for r, (x, y) in zip(self.rects, best): r["x"], r["y"], r["d"] = x, y, lo
    def write(self, path, fault):
        self.layout(); pic = np.full((PIX, PIX, 3), .3); size = np.ptp(np.array(self.at), axis=0).max(); rough = np.full((PIX, PIX, 3), [1., .7, 0.])
        for i, r in enumerate(self.rects):
            w, h = max(int(r["w"] * r["d"]), 2) + 4, max(int(r["h"] * r["d"]), 2) + 4; y0, x0 = r["y"] - 2, r["x"] - 2
            y, x = np.mgrid[0:h, 0:w]; x, y = (x - 1.5) / r["d"], (y - 1.5) / r["d"]
            pic[y0:y0 + h, x0:x0 + w] = paint(r, x, y, size, i if fault != "twins" else 3, fault); rough[y0:y0 + h, x0:x0 + w, 2] = 1. if r["kind"] == "metal" and fault != "even" else 0.; rough[y0:y0 + h, x0:x0 + w, 1] = .45 if r["kind"] == "metal" else .75
        def png(a): b = io.BytesIO(); Image.fromarray((np.clip(a, 0, 1) * 255 + .5).astype(np.uint8)).save(b, "PNG"); return b.getvalue()
        at = np.array(self.at, np.float32)[:, [0, 2, 1]] * [1, 1, -1]; nor = np.array(self.nor, np.float32)[:, [0, 2, 1]] * [1, 1, -1]
        uv = np.array([((self.rects[r]["x"] + u * self.rects[r]["d"]) / PIX, (self.rects[r]["y"] + v * self.rects[r]["d"]) / PIX) for r, u, v in self.uv], np.float32)
        parts = [at.astype(np.float32).tobytes(), nor.astype(np.float32).tobytes(), uv.tobytes(), np.array(self.tri, np.uint32).tobytes(), png(pic), png(rough)]
        views, blob = [], b""
        for p in parts: views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": len(p)}); blob += p + b"\0" * (-len(p) % 4)
        n = len(self.at); name = os.path.basename(path)[:-4]
        doc = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0, "name": name}], "meshes": [{"name": name, "primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2}, "indices": 3, "material": 0}]}],
            "materials": [{"name": "M", "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicRoughnessTexture": {"index": 1}}}], "textures": [{"source": 0}, {"source": 1}], "images": [{"bufferView": 4, "mimeType": "image/png"}, {"bufferView": 5, "mimeType": "image/png"}],
            "accessors": [{"bufferView": 0, "componentType": 5126, "count": n, "type": "VEC3", "min": at.min(0).tolist(), "max": at.max(0).tolist()}, {"bufferView": 1, "componentType": 5126, "count": n, "type": "VEC3"}, {"bufferView": 2, "componentType": 5126, "count": n, "type": "VEC2"}, {"bufferView": 3, "componentType": 5125, "count": len(self.tri) * 3, "type": "SCALAR"}],
            "bufferViews": views, "buffers": [{"byteLength": len(blob)}]}
        j = json.dumps(doc).encode(); j += b" " * (-len(j) % 4)
        open(path, "wb").write(struct.pack("<4sII", b"glTF", 2, 12 + 8 + len(j) + 8 + len(blob)) + struct.pack("<II", len(j), 0x4e4f534a) + j + struct.pack("<II", len(blob), 0x004e4942) + blob)
def paint(r, x, y, size, seed, fault):
    """The colour of a rectangle, x and y in metres on it, `size` the longest side of the whole."""
    c, s, kind = np.array(r["color"], float), seed * 101 + 7, r["kind"]; u = size / 14; ox, oy = seed * 3.7, seed * 5.3
    if fault == "even": c, kind = np.array([.52, .5, .47]), "plain"
    if fault == "dark": c = np.array([.035, .035, .04]) + c * .03
    e = np.full(x.shape, 9.)
    if r["disc"]: e = r["w"] / 2 - np.hypot(x - r["w"] / 2, y - r["h"] / 2)
    elif r["rims"]: e = np.minimum(y, r["h"] - y) if r["rims"] == "ns" else np.minimum(np.minimum(x, r["w"] - x), np.minimum(y, r["h"] - y))
    if fault == "blotch":
        l = .72 + .56 * noise(x / u / .75 + ox, y / u / .75 + oy, s)
        return c * l[..., None]
    if fault == "blank": return np.broadcast_to(c, x.shape + (3,))
    along, over = (x, y) if (r["along"] == 0) != (fault == "grain") else (y, x)
    if kind == "wood":
        ring = many(along / u * .25 + ox, over / u * 5 + oy, s, 5, .7); knot = many(along / u * .8 + oy, over / u * 1.6, s + 3, 3)
        l = .62 + .7 * ring + .25 * (knot - .5) - .25 * (noise(along / u * 1.1, over / u * 22 + ox, s + 9) > .86)
    elif kind == "plain": l = 1. + .02 * (many(x / u * 3, y / u * 3, s) - .5)
    else:
        l = .7 + .6 * many(x / u * 1.1 + ox, y / u * 1.1 + oy, s, 7, .72) - .3 * (noise(x / u * 9 + ox, y / u * 9, s + 4) > .9)
    if fault == "wear": l = l + .75 * np.clip((size * .009 - e) / (size * .003), 0, 1)
    elif fault not in ("even", "dark", "enters"):  # worn here and there, dirt where it is low and in the corners
        l = l + .4 * np.clip((size * .006 - e) / (size * .004), 0, 1) * np.clip(many(x / u * 1.3 + 9, y / u * 1.3 + ox, s + 5, 4) * 6 - 3.2, 0, 1)
        l = l * (1 - .3 * np.clip(many(x / u * .6, y / u * .6 + oy, s + 6, 5) * 4 - 2.1, 0, 1))
    return np.clip(c * np.clip(l, .05, 3)[..., None], 0, 1)
WOOD, DARKWOOD, IRON, CLAY, STONE, BRASS, RED = (.52, .37, .23), (.33, .22, .14), (.36, .37, .39), (.63, .4, .28), (.52, .51, .47), (.72, .56, .28), (.5, .16, .13)
def arc(a, b, bulge, n=16): t = np.linspace(0, 1, n)[:, None]; a, b, c = map(np.array, (a, b, bulge)); return a * (1 - t) ** 2 + 2 * c * t * (1 - t) + b * t ** 2
def bucket(m, fault):
    n = 14
    for k in range(n):
        a = k * 2 * np.pi / n; m.box((.0585, .014, .26), (np.cos(a) * .125, np.sin(a) * .125, .14), "wood", WOOD if k % 3 else DARKWOOD, (0, 0, np.degrees(a) + 90), .003)
    for z in (.05, .22): m.lathe([(.124, z - .012), (.1375, z - .012), (.1375, z + .012), (.124, z + .012)], (0, 0, 0), "metal", IRON)
    m.lathe([(0, .02), (.12, .02), (.12, .035), (0, .035)], (0, 0, 0), "wood", DARKWOOD)
    for s in (-1, 1): m.lathe([(0, 0), (.014, 0), (.012, .008), (0, .009)], (s * .134, 0, .245), "metal", IRON, (0, 90 * s, 0))
    m.tube(arc((-.142, 0, .245), (.142, 0, .245), (0, 0, .62), 24), .005, "metal", IRON)
def ladder(m, fault):
    for s in (-1, 1): m.box((.045, .07, 2.0), (s * .2, 0, 1.0), "wood", WOOD, bev=.006, along=2)
    for k in range(6): m.box((.36, .035, .05), (0, 0, .2 + .32 * k), "wood", DARKWOOD, (0, 0, 0), .006); [m.lathe([(0, 0), (.012, 0), (.01, .006), (0, .007)], (s * .2, -.035, .2 + .32 * k), "metal", IRON, (90, 0, 0), 16) for s in (-1, 1)]
def anvil(m, fault):
    m.box((.3, .22, .07), (0, 0, .035), "metal", IRON, bev=.012); m.box((.2, .13, .03), (0, 0, .085), "metal", IRON, bev=.008); m.box((.13, .09, .12), (0, 0, .15), "metal", IRON, bev=.01); m.box((.34, .13, .09), (.02, 0, .25), "metal", IRON, bev=.01)
    m.lathe([(.05, 0), (.045, .06), (.034, .12), (.018, .17), (.006, .19), (0, .192)], (-.145, 0, .262), "metal", IRON, (0, -90, 0))
    m.lathe([(.05, 0), (.062, 0), (.062, .012), (.05, .012)], (-.15, 0, .262), "metal", IRON, (0, -90, 0)) if fault != "enters" else None
    m.lathe([(0, -.36), (.19, -.36), (.18, -.2), (.185, -.004), (0, -.004)], (0, 0, 0), "wood", DARKWOOD)
def mug(m, fault):
    m.lathe([(0, 0), (.04, 0), (.043, .012), (.038, .02), (.041, .06), (.04, .1), (.043, .112), (.037, .112), (.034, .02), (0, .016)], (0, 0, 0), "clay", CLAY)
    m.tube(arc((.038, 0, .09), (.038, 0, .032), (.105, 0, .066), 18), .0062, "clay", CLAY)
    if fault != "enters":
        for z in (.032, .09): m.lathe([(.006, 0), (.0115, 0), (.0095, .004), (.006, .005)], (.0385, 0, z), "clay", STONE, (0, 90, 0))
def cart(m, fault):
    for k in range(5): m.box((1.2, .13, .03), (0, (k - 2) * .135, .5), "wood", WOOD if k % 2 else DARKWOOD, bev=.005, seed=k)
    for s in (-1, 1): m.box((1.2, .03, .16), (0, s * .345, .595), "wood", WOOD, bev=.005); m.box((1.9, .05, .05), (.42, s * .24, .46), "wood", DARKWOOD, bev=.008)
    m.box((.05, .9, .05), (0, 0, .33), "wood", DARKWOOD, bev=.008)
    for s in (-1, 1):
        y = s * .43
        m.lathe([(.26, -.022), (.31, -.022), (.31, .022), (.26, .022), (.26, -.022)], (0, y, .33), "wood", WOOD, (90, 0, 0)); m.lathe([(.309, -.024), (.318, -.024), (.318, .024), (.309, .024)], (0, y, .33), "metal", IRON, (90, 0, 0)); m.lathe([(0, -.05), (.05, -.05), (.058, 0), (.05, .05), (0, .05)], (0, y, .33), "wood", DARKWOOD, (90, 0, 0))
        for k in range(8): a = k * np.pi / 4; m.box((.24, .024, .03), (np.cos(a) * .155, y, .33 + np.sin(a) * .155), "wood", DARKWOOD, (0, -np.degrees(a), 0), .004)
    for k, x in enumerate((-.36, 0., .36)): m.box((.27, .24, .2), (x, (-.1, .1, -.05)[k] if fault != "twins" else 0., .62), "stone", STONE, (0, 0, 20 * k if fault != "twins" else 0), .02, wob=.035, seed=k if fault != "twins" else 1)
def vase(m, fault):
    t = np.linspace(0, 1, 26); r = .05 + .075 * np.sin(np.pi * (t * .86 + .06)) ** 1.6 + .012 * np.clip(t * 8 - 7, 0, 1)
    m.lathe([(0, 0), (.05, 0)] + [(a, .01 + .3 * b) for a, b in zip(r, t)] + [(r[-1] - .008, .312), (r[-1] - .014, .29), (0, .28)], (0, 0, 0), "clay", (.32, .42, .47))
def cabinet(m, fault):
    for s in (-1, 1): m.box((.03, .36, .82), (s * .285, 0, .49), "wood", WOOD, bev=.004, along=2)
    for z in (.095, .885): m.box((.64 if z > .5 else .6, .4 if z > .5 else .36, .03), (0, 0, z), "wood", DARKWOOD, bev=.006)
    m.box((.54, .012, .77), (0, .17, .49), "wood", DARKWOOD, bev=.002, along=2)
    for s in (-1, 1):
        for x in (-1, 1): m.box((.045, .022, .5), (s * .136 + x * .11, -.175, .37), "wood", WOOD, bev=.004, along=2)
        for z in (.142, .598): m.box((.176, .022, .045), (s * .136, -.175, z), "wood", WOOD, bev=.004)
        m.box((.18, .01, .42), (s * .136, -.17, .37), "wood", DARKWOOD, bev=.002, along=2)
        m.box((.262, .024, .2), (s * .136, -.175, .755), "wood", WOOD, bev=.006)
        m.lathe([(0, 0), (.02, 0), (.02, .004), (.009, .008), (.009, .014), (.018, .022), (.014, .032), (0, .034)], (s * .136, -.187, .755), "metal", BRASS, (90, 0, 0)); m.lathe([(0, 0), (.016, 0), (.016, .004), (.007, .007), (.007, .012), (.014, .018), (.011, .026), (0, .027)], (s * .026, -.186, .37), "metal", BRASS, (90, 0, 0))
    for x in (-1, 1):
        for y in (-1, 1): m.box((.045, .045, .08), (x * .27, y * .15, .04), "wood", DARKWOOD, bev=.006)
def lamp(m, fault):
    m.lathe([(0, 0), (.09, 0), (.095, .012), (.08, .024), (.04, .034), (.022, .05), (.015, .09), (.02, .11), (.013, .13), (.012, .3), (.02, .31), (.02, .325), (0, .325)], (0, 0, 0), "metal", BRASS)
    m.lathe([(.125, .27), (.128, .272), (.075, .43), (.07, .43), (.122, .272), (.125, .27)], (0, 0, 0), "cloth", RED); m.lathe([(.122, .266), (.131, .266), (.131, .276), (.122, .276), (.122, .266)], (0, 0, 0), "metal", BRASS); m.lathe([(.069, .426), (.078, .426), (.078, .434), (.069, .434), (.069, .426)], (0, 0, 0), "metal", BRASS)
    for k in range(3): a = k * 2 * np.pi / 3; m.tube([(np.cos(a) * r, np.sin(a) * r, .318 + .112 * r / .072) for r in np.linspace(.01, .072, 5)], .002, "metal", BRASS, 10)
def table(m, fault):
    for k in range(4): m.box((.9, .148, .035), (0, (k - 1.5) * .15, .72), "wood", WOOD if k % 2 else DARKWOOD, bev=.005)
    for y in (-.24, .24): m.box((.78, .03, .09), (0, y, .655), "wood", DARKWOOD, bev=.004)
    for x in (-.4, .4):
        m.box((.03, .5, .09), (x, 0, .655), "wood", DARKWOOD, bev=.004)
        for y in (-.24, .24):
            m.box((.07, .07, .14), (x, y, .635), "wood", WOOD, bev=.006, along=2)
            m.lathe([(0, 0), (.022, 0), (.026, .02), (.02, .06), (.024, .2), (.031, .42), (.022, .47), (.033, .5), (.033, .56), (0, .56)], (x, y, 0), "wood", WOOD)
def milestone(m, fault):
    m.box((.4, .3, .16), (0, 0, .08), "stone", STONE, bev=.02, wob=.012, seed=2); m.box((.3, .2, .62), (0, 0, .45), "stone", (.58, .56, .5), bev=.018, wob=.01, seed=4); m.box((.2, .012, .2), (0, -.103, .5), "metal", IRON, bev=.003)
    m.lathe([(.0, -.1), (.15, -.1), (.15, .1), (0, .1)], (0, 0, .755), "stone", (.58, .56, .5), (90, 0, 0))
HAS = {bucket: "blotch wear dark even grain sharp", ladder: "blotch wear dark even grain sharp blank", anvil: "blotch wear dark even corners enters sharp blank", mug: "blotch dark enters corners even", cart: "blotch wear dark even grain corners sharp twins", vase: "blotch dark corners", cabinet: "blotch wear dark even grain blank sharp", lamp: "blotch dark even corners", table: "blotch wear dark even grain corners sharp", milestone: "blotch wear dark even blank"}
def one(job):
    f, fault, d = job; m = Model(seg=9 if fault == "corners" else 40, bevel=fault != "sharp"); f(m, fault); m.write(f"{d}/SM_{f.__name__}_{fault}.glb", fault)
if __name__ == "__main__":
    import multiprocessing as mp
    jobs = []
    for f, has in HAS.items():
        if sys.argv[2:] and f.__name__ not in sys.argv[2:]: continue
        d = f"{sys.argv[1]}/{f.__name__}/out"; os.makedirs(d, exist_ok=True); jobs += [(f, x, d) for x in ["good"] + has.split()]
    with mp.Pool(min(4, os.cpu_count() or 1)) as p: p.map(one, jobs, 1)
