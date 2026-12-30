#!/usr/bin/env python3
# spoil.py <model.glb> <folder> [kind ..]: a sound model spoilt in one way a maker does by mistake, a file for each, to see whether skin_of/ tells it
# (and what of it a sound one is told of: nothing). Takes a .glb with pictures of its own, one set of UVs, no KHR_texture_transform. Needs numpy and Pillow.
import io, json, os, struct, sys
import numpy as np
from PIL import Image

KIND = {5121: np.uint8, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
WIDE = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}
to_light = lambda c: np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4)
to_screen = lambda c: np.where(c <= .0031308, c * 12.92, 1.055 * np.maximum(c, 1e-9) ** (1 / 2.4) - .055)

class Model:
    def __init__(self, path):
        b = open(path, "rb").read()
        n = struct.unpack("<I", b[12:16])[0]
        self.j, self.bin = json.loads(b[20:20 + n]), b[28 + n:]
        self.new = {}
    def view(self, i):
        v = self.j["bufferViews"][i]
        return self.bin[v.get("byteOffset", 0):v.get("byteOffset", 0) + v["byteLength"]]
    def acc(self, i):
        a = self.j["accessors"][i]; v = self.j["bufferViews"][a["bufferView"]]; k = WIDE[a["type"]]; t = np.dtype(KIND[a["componentType"]])
        at = v.get("byteOffset", 0) + a.get("byteOffset", 0); step = v.get("byteStride", k * t.itemsize)
        raw = np.lib.stride_tricks.as_strided(np.frombuffer(self.bin, np.uint8, offset=at), (a["count"], k * t.itemsize), (step, 1))
        return np.frombuffer(raw.tobytes(), t).reshape(-1, k)
    def image(self, tex): return self.j["textures"][tex["index"]]["source"]
    def pic(self, tex, mode="RGB"):
        i = self.image(tex)
        return np.asarray(Image.open(io.BytesIO(self.view(self.j["images"][i]["bufferView"]))).convert(mode)).astype(np.float32) / 255
    def put(self, pic):
        """A new picture; its texture's number."""
        o = io.BytesIO(); Image.fromarray(np.clip(pic * 255 + .5, 0, 255).astype(np.uint8)).save(o, "PNG", compress_level=1)
        self.new[len(self.j["images"])] = o.getvalue()
        self.j["images"].append({"mimeType": "image/png"}); self.j["textures"].append({"source": len(self.j["images"]) - 1})
        return {"index": len(self.j["textures"]) - 1}
    def write(self, path):
        used = set()
        for m in self.j["materials"]:
            for t in walk(m): used.add(t["index"])
        bin_, views = bytearray(), []
        gone = {im["bufferView"] for i, im in enumerate(self.j["images"]) if "bufferView" in im and not any(self.j["textures"][t].get("source") == i for t in used)}
        for i, v in enumerate(self.j["bufferViews"]):
            d = b"\0\0\0\0" if i in gone else self.view(i)
            views.append({**v, "byteOffset": len(bin_), "byteLength": len(d)}); bin_ += d + b"\0" * (-len(d) % 4)
        for i, d in self.new.items(): self.j["images"][i]["bufferView"] = len(views); views.append({"buffer": 0, "byteOffset": len(bin_), "byteLength": len(d)}); bin_ += d + b"\0" * (-len(d) % 4)
        self.j["bufferViews"] = views; self.j["buffers"] = [{"byteLength": len(bin_)}]
        t = json.dumps(self.j).encode(); t += b" " * (-len(t) % 4)
        open(path, "wb").write(b"glTF" + struct.pack("<II", 2, 28 + len(t) + len(bin_)) + struct.pack("<I", len(t)) + b"JSON" + t + struct.pack("<I", len(bin_)) + b"BIN\0" + bin_)
def walk(o):
    if isinstance(o, dict):
        for k, v in o.items():
            if k.endswith("Texture") and isinstance(v, dict): yield v
            else: yield from walk(v)

def laid(m, mat, side=1024):
    """Of each pixel of its picture: whether it is in use, and which way the surface looks there."""
    used, way = np.zeros((side, side), bool), np.zeros((side, side, 3), np.float32)
    for mesh in m.j["meshes"]:
        for p in mesh["primitives"]:
            if p.get("material") != mat or "TEXCOORD_0" not in p["attributes"]: continue
            at, uv = m.acc(p["attributes"]["POSITION"]).astype(np.float64), m.acc(p["attributes"]["TEXCOORD_0"]).astype(np.float64)
            t = (m.acc(p["indices"])[:, 0] if "indices" in p else np.arange(len(at))).astype(np.int64).reshape(-1, 3)
            n = np.cross(at[t[:, 1]] - at[t[:, 0]], at[t[:, 2]] - at[t[:, 0]]); n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-20)
            # The smooth way at each point, so that the light is as a renderer gives it.
            s = np.zeros_like(at)
            for k in range(3): np.add.at(s, t[:, k], n)
            s /= np.maximum(np.linalg.norm(s, axis=1, keepdims=True), 1e-20)
            q = (uv[t] - np.floor(uv[t].mean(1, keepdims=True))) * side
            for i in range(len(t)):
                a, b, c = q[i]; lo = np.maximum(np.floor(q[i].min(0)).astype(int), 0); hi = np.minimum(np.ceil(q[i].max(0)).astype(int) + 1, side)
                det = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])
                if abs(det) < 1e-9 or (hi <= lo).any(): continue
                X, Y = np.meshgrid(np.arange(lo[0], hi[0]) + .5 - a[0], np.arange(lo[1], hi[1]) + .5 - a[1])
                u = (X * (c[1] - a[1]) - Y * (c[0] - a[0])) / det; v = (Y * (b[0] - a[0]) - X * (b[1] - a[1])) / det
                e = .02; is_ = (u >= -e) & (v >= -e) & (u + v <= 1 + e)
                w = s[t[i, 0]] * (1 - u - v)[..., None] + s[t[i, 1]] * u[..., None] + s[t[i, 2]] * v[..., None]
                used[lo[1]:hi[1], lo[0]:hi[0]] |= is_; way[lo[1]:hi[1], lo[0]:hi[0]][is_] = w[is_]
    return used, way
def sized(a, like, smooth=True):
    h, w = like.shape[:2]
    if a.ndim == 2: return np.asarray(Image.fromarray((a * 255).astype(np.uint8)).resize((w, h), Image.BILINEAR if smooth else Image.NEAREST)).astype(np.float32) / 255
    return np.stack([sized(a[..., k] * .5 + .5, like) * 2 - 1 for k in range(a.shape[2])], -1)

def spoil(path, kind, seen={}):
    m = Model(path); r = np.random.default_rng(5)
    mats = [(i, x) for i, x in enumerate(m.j["materials"]) if "baseColorTexture" in x.get("pbrMetallicRoughness", {})]
    if not mats: return None
    # The stuff that has the most pictures; where several do, the first.
    i, x = max(mats, key=lambda q: ("normalTexture" in q[1]) + ("metallicRoughnessTexture" in q[1]["pbrMetallicRoughness"])); b = x["pbrMetallicRoughness"]
    color = to_light(m.pic(b["baseColorTexture"]))
    orm = m.pic(b["metallicRoughnessTexture"]) if "metallicRoughnessTexture" in b else None
    bump = m.pic(x["normalTexture"]) if "normalTexture" in x else None
    if kind in ("lit", "lit_soft", "lit_top", "black_beyond", "white_beyond", "object", "seams"):
        if (path, i) not in seen: seen[path, i] = laid(m, i)
        used, way = seen[path, i]
    paint = lambda c: b.__setitem__("baseColorTexture", m.put(to_screen(np.clip(c, 0, 1))))
    def stuff(rough=None, metal=None):
        o = np.ones(color.shape[:2] + (3,), np.float32); o[..., 1] = .6; o[..., 2] = 0
        if orm is not None: o = orm.copy()
        if rough is not None: o[..., 1] = rough
        if metal is not None: o[..., 2] = metal
        b["metallicRoughnessTexture"] = m.put(o); b["metallicFactor"] = b["roughnessFactor"] = 1
    if kind == "sound": pass
    elif kind == "dark": paint(color * .003 / max(color.mean(), .1))
    elif kind == "bright": paint(.94 + color * .06)
    elif kind.startswith("lit"):
        d = {"lit": (.5, .7, .5), "lit_soft": (.5, .7, .5), "lit_top": (0, 1, 0)}[kind]; d = np.array(d) / np.linalg.norm(d); low = .55 if kind == "lit_soft" else .2
        paint(color * (low + (1 - low) * np.maximum(sized(way, color) @ d, 0))[..., None])
    elif kind == "rough_one": stuff(rough=.5)
    elif kind == "rough_turned":
        if orm is None: return None
        stuff(rough=1 - orm[..., 1])
    elif kind == "metal_copy":
        if orm is None: return None
        b["metallicRoughnessTexture"] = m.put(np.repeat(orm[..., 1:2], 3, 2)); b["metallicFactor"] = b["roughnessFactor"] = 1
    elif kind == "metal_half": stuff(metal=.5)
    elif kind == "metal_unsaid": b.pop("metallicRoughnessTexture", 0); b.pop("metallicFactor", 0); b.pop("roughnessFactor", 0)
    elif kind == "metal_dark": stuff(metal=1); paint(color * .03 / max(color.mean(), .1))
    elif kind in ("green", "brightened", "darkened", "height", "color_there", "object", "fine_green"):
        if bump is None: return None
        o = bump.copy()
        if kind == "green": o[..., 1] = 1 - o[..., 1]
        elif kind == "brightened": o = to_screen(o)
        elif kind == "darkened": o = to_light(o)
        elif kind == "height": o = np.repeat(to_screen(color).mean(2, keepdims=True), 3, 2)
        elif kind == "color_there": x["normalTexture"] = {"index": b["baseColorTexture"]["index"]}; o = None
        elif kind == "object": o = sized(way, bump) * .5 + .5
        elif kind == "fine_green":        # grain laid over it whose green points down
            h, w = o.shape[:2]; g = r.normal(size=(h, w)).astype(np.float32); g = sum(np.roll(g, (i, k), (0, 1)) for i in range(3) for k in range(3)) / 9
            o[..., 0] -= .35 * (np.roll(g, -1, 1) - np.roll(g, 1, 1)); o[..., 1] -= .35 * (np.roll(g, -1, 0) - np.roll(g, 1, 0))
        if o is not None: x["normalTexture"] = m.put(o)
    elif kind == "patch":                 # one patch of noise, eight times across
        n = color.shape[0] // 8; g = r.normal(size=(n, n)); g = (g + np.roll(g, 1, 0) + np.roll(g, 1, 1)) / 2
        paint(color * np.clip(1 + .22 * np.tile(g, (9, 9 * color.shape[1] // color.shape[0]))[:color.shape[0], :color.shape[1]], .3, 2)[..., None])
    elif kind in ("black_beyond", "white_beyond"):
        u = sized(used.astype(np.float32), color, False) > .5; c = color.copy(); c[~u] = 0. if kind[0] == "b" else 1.; paint(c)
    elif kind == "blur":                  # a quarter of it from a picture a sixteenth as large
        h, w = color.shape[:2]; s = np.asarray(Image.fromarray((to_screen(color) * 255).astype(np.uint8)).resize((w // 12, h // 12), Image.BOX).resize((w, h), Image.BICUBIC)).astype(np.float32) / 255
        c = color.copy(); c[h // 4:h * 3 // 4, w // 4:w * 3 // 4] = to_light(s)[h // 4:h * 3 // 4, w // 4:w * 3 // 4]; paint(c)
    else: raise SystemExit(f"no such kind: {kind}")
    return m
KINDS = "sound dark bright lit lit_soft lit_top rough_one rough_turned metal_copy metal_half metal_unsaid metal_dark green brightened darkened height color_there object fine_green patch black_beyond white_beyond blur".split()
if __name__ == "__main__":
    path, out, *kinds = sys.argv[1:]
    os.makedirs(out, exist_ok=True)
    name = os.path.splitext(os.path.basename(path))[0]
    for k in kinds or KINDS:
        m = spoil(path, k)
        if m: m.write(os.path.join(out, f"{name}.{k}.glb"))
