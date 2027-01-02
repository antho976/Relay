"""There and back: python3 back.py <relay-art>. Files with every field glTF has that a mesh can be of, and every extension write() knows, are built here byte by byte, read, written and read again, and each field is
held against what it says: what a picture is once its number is in it, where every point stands at any moment of every clip, by sums of this file's own. FIELDS names all of them: one that turns up in any file here,
ours or built, and is not in it, makes this fail. So whoever writes something new into a .glb says here how it is held.   python3 back.py <relay-art> a.glb b.glb ..: those files there and back, and what differs."""
import atexit
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import zlib

import numpy as np

FILES = [os.path.abspath(x) for x in sys.argv[2:]]
os.environ.update(RELAY_ART=os.path.abspath(sys.argv[1]), RELAY_ART_NOW="1")
sys.path.insert(0, os.environ.get("DOOR") or os.path.dirname(os.path.abspath(__file__)))
os.chdir(tempfile.mkdtemp())
atexit.register(shutil.rmtree, os.getcwd(), True)
os.environ.update(RELAY_ART_SOCKET=os.path.abspath("s"), XDG_CACHE_HOME=os.path.abspath("store"))
import relay_art as ra  # noqa: E402

bad = []


def told(what, ok, more=""):
    if not ok or not FILES:
        print("ok  " if ok else "BAD ", what, "" if ok else str(more)[:600])
    if not ok:
        bad.append(what)


# Every field, and how this file holds it: "held": told() below compares it; "anew": it is made again and says the same (numbers of accessors, tangents); "said": read() says in words that it does not come along.
FIELDS = {
    "anew": """asset/version asset/generator asset/copyright scene scenes/name scenes/nodes extensionsUsed extensionsRequired buffers/byteLength bufferViews/buffer bufferViews/byteOffset bufferViews/byteLength bufferViews/byteStride bufferViews/target
        accessors/bufferView accessors/byteOffset accessors/componentType accessors/count accessors/type accessors/normalized accessors/min accessors/max accessors/sparse/count accessors/sparse/indices/bufferView accessors/sparse/indices/byteOffset
        accessors/sparse/indices/componentType accessors/sparse/values/bufferView accessors/sparse/values/byteOffset images/bufferView images/mimeType images/name images/uri textures/source textures/sampler textures/name textures/extensions/EXT_texture_webp/source
        meshes/name meshes/primitives/attributes/TANGENT meshes/primitives/targets/NORMAL meshes/primitives/targets/TANGENT skins/name skins/skeleton materials/extras/relay/under materials/extras/relay/tint materials/extras/relay/sheer
        nodes/extras/relay/strips animations/extras/events/*""",
    "held": """nodes/name nodes/mesh nodes/skin nodes/children nodes/translation nodes/rotation nodes/scale nodes/matrix skins/joints skins/inverseBindMatrices samplers/wrapS samplers/wrapT samplers/magFilter samplers/minFilter
        meshes/primitives/mode meshes/primitives/indices meshes/primitives/material meshes/extras/targetNames meshes/primitives/attributes/POSITION meshes/primitives/attributes/NORMAL meshes/primitives/attributes/TEXCOORD_0 meshes/primitives/attributes/TEXCOORD_1
        meshes/primitives/attributes/COLOR_0 meshes/primitives/attributes/JOINTS_0 meshes/primitives/attributes/WEIGHTS_0 meshes/primitives/attributes/JOINTS_1 meshes/primitives/attributes/WEIGHTS_1 meshes/primitives/targets/POSITION
        animations/name animations/extras/fps animations/extras/loop animations/channels/sampler animations/channels/target/node animations/channels/target/path animations/samplers/input animations/samplers/output animations/samplers/interpolation
        materials/name materials/doubleSided materials/alphaMode materials/alphaCutoff materials/emissiveFactor materials/emissiveTexture/index materials/normalTexture/index materials/normalTexture/scale materials/occlusionTexture/index materials/occlusionTexture/strength
        materials/*Texture/texCoord materials/pbrMetallicRoughness/*Texture/texCoord materials/*Texture/extensions/KHR_texture_transform/* materials/pbrMetallicRoughness/*Texture/extensions/KHR_texture_transform/*
        materials/pbrMetallicRoughness/baseColorFactor materials/pbrMetallicRoughness/baseColorTexture/index materials/pbrMetallicRoughness/metallicFactor materials/pbrMetallicRoughness/roughnessFactor materials/pbrMetallicRoughness/metallicRoughnessTexture/index
        materials/extensions/KHR_materials_* materials/extras/relay/* materials/extras/relay materials/extras/mine/id""",
    "said": """cameras/* nodes/camera extensions/KHR_lights_punctual/* nodes/extensions/* nodes/extras/* nodes/weights meshes/weights meshes/primitives/attributes/COLOR_1 meshes/primitives/attributes/TEXCOORD_2 meshes/primitives/attributes/_*"""}
FIELDS = {how: [re.compile(re.escape(x).replace(r"\*", ".*") + r"\Z") for x in all_.split()] for how, all_ in FIELDS.items()}


def spelled(x, at=""):
    if isinstance(x, dict) and x:
        return {k for n, y in x.items() for k in spelled(y, f"{at}/{n}" if at else n)}
    return {k for y in x for k in spelled(y, at)} if isinstance(x, list) and x else {at}


def unknown(j):
    return sorted(p for p in spelled(j) if not any(f.match(p) for l in FIELDS.values() for f in l))


# ---- a .glb by itself: what it says, and where all of it stands at a time
NUMS = {5120: "i1", 5121: "u1", 5122: "<i2", 5123: "<u2", 5125: "<u4", 5126: "<f4"}
WIDE = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


class File:
    def __init__(self, path):
        with open(path, "rb") as f:
            b = f.read()
        n = struct.unpack_from("<I", b, 12)[0]
        self.j, self.b = json.loads(b[20:20 + n]), b[28 + n:]
        self.up = {k: i for i, x in enumerate(self.j["nodes"]) for k in x.get("children", ())}

    def view(self, i):
        v = self.j["bufferViews"][i]
        return self.b[v.get("byteOffset", 0):v.get("byteOffset", 0) + v["byteLength"]], v.get("byteStride")

    def rows(self, view, offset, kind, many, wide, normal):
        t = np.dtype(NUMS[kind])
        b, step = self.view(view)
        step = step or t.itemsize * wide
        o = np.ndarray((many, wide), t, b, offset, (step, t.itemsize))
        return np.maximum(o / float(np.iinfo(t).max), -1) if normal else o.astype(float)

    def __call__(self, i):
        a = self.j["accessors"][i]
        wide, normal = WIDE[a["type"]], a.get("normalized", False)
        o = self.rows(a["bufferView"], a.get("byteOffset", 0), a["componentType"], a["count"], wide, normal) if "bufferView" in a else np.zeros((a["count"], wide))
        if s := a.get("sparse"):
            at = self.rows(s["indices"]["bufferView"], s["indices"].get("byteOffset", 0), s["indices"]["componentType"], s["count"], 1, False).astype(int)[:, 0]
            o[at] = self.rows(s["values"]["bufferView"], s["values"].get("byteOffset", 0), a["componentType"], s["count"], wide, normal)
        return o

    def length(self, a):
        return max(float(self(s["input"]).max()) for s in a["samplers"])

    def at(self, clip=None, time=0.):
        """Every triangle as it stands: {stuff: (k, 3, 3)}, sorted so that two files can be held together."""
        nodes, moved, weights = self.j["nodes"], {}, {}
        for c in clip["channels"] if clip else ():
            s = clip["samplers"][c["sampler"]]
            x = self.sampled(self(s["input"])[:, 0], self(s["output"]), s.get("interpolation", "LINEAR"), time, c["target"]["path"] == "rotation")
            (weights if c["target"]["path"] == "weights" else moved).setdefault(c["target"]["node"], {})[c["target"]["path"]] = x

        def own(i):
            x = {**nodes[i], **moved.get(i, {})}
            if "matrix" in x and i not in moved:
                return np.reshape(x["matrix"], (4, 4)).T
            m, (a, b, c, d) = np.eye(4), np.asarray(x.get("rotation", (0, 0, 0, 1)), float) / np.linalg.norm(x.get("rotation", (0, 0, 0, 1)))
            m[:3, :3] = np.array([[1 - 2 * (b * b + c * c), 2 * (a * b - c * d), 2 * (a * c + b * d)], [2 * (a * b + c * d), 1 - 2 * (a * a + c * c), 2 * (b * c - a * d)], [2 * (a * c - b * d), 2 * (b * c + a * d), 1 - 2 * (a * a + b * b)]]) * x.get("scale", (1, 1, 1))
            m[:3, 3] = x.get("translation", (0, 0, 0))
            return m

        def world(i):
            m = own(i)
            while i in self.up:
                i = self.up[i]
                m = own(i) @ m
            return m
        o, self.corners = {}, {}
        for i, node in enumerate(nodes):
            if "mesh" not in node or node.get("name", "").startswith("UCX_"):
                continue
            mesh, how = self.j["meshes"][node["mesh"]], weights.get(i, {}).get("weights")
            for p in mesh["primitives"]:
                a = p["attributes"]
                v = self(a["POSITION"])
                for w, t in zip(how if how is not None else (), p.get("targets", ())):
                    v = v + w * self(t["POSITION"])
                v, n = np.c_[v, np.ones(len(v))], self(a["NORMAL"]) if "NORMAL" in a else np.zeros((len(v), 3))
                if "skin" in node:
                    skin = self.j["skins"][node["skin"]]
                    by = np.stack([world(k) for k in skin["joints"]]) @ self(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1)
                    g = np.concatenate([self(a[f"JOINTS_{k}"]) for k in (0, 1) if f"JOINTS_{k}" in a], 1).astype(int)
                    w = np.concatenate([self(a[f"WEIGHTS_{k}"]) for k in (0, 1) if f"WEIGHTS_{k}" in a], 1)
                    by = np.einsum("nk,nkij->nij", w / w.sum(1, keepdims=True), by[g])
                else:
                    by = np.broadcast_to(world(i), (len(v), 4, 4))
                v = np.einsum("nij,nj->ni", by, v)[:, :3]
                f = self(p["indices"]).astype(int).reshape(-1, 3) if "indices" in p else np.arange(len(v)).reshape(-1, 3)
                if "skin" not in node and np.linalg.det(world(i)[:3, :3]) < 0:
                    f = f[:, ::-1]
                name = self.j["materials"][p["material"]].get("name", "Body") if "material" in p else "Body"
                o.setdefault(name, []).append(v[f])
                if clip is None:
                    # Its ways and its uv, as its first picture asks for them, by corner.
                    n = np.einsum("nij,nj->ni", np.linalg.inv(by[:, :3, :3]).transpose(0, 2, 1), n)
                    m = self.j["materials"][p["material"]] if "material" in p else {}
                    t = next((t for t in (*(m.get("pbrMetallicRoughness", {}).get(k) for k in ("baseColorTexture", "metallicRoughnessTexture")), m.get("normalTexture")) if t), {})
                    uv, t = a.get(f"TEXCOORD_{t.get('texCoord', 0)}", a.get("TEXCOORD_0")), t.get("extensions", {}).get("KHR_texture_transform", {})
                    uv, r = (self(uv) if uv is not None else np.full((len(v), 2), np.nan)) * t.get("scale", (1, 1)), t.get("rotation", 0)
                    uv = np.c_[uv[:, 0] * np.cos(r) + uv[:, 1] * np.sin(r), uv[:, 1] * np.cos(r) - uv[:, 0] * np.sin(r)] + t.get("offset", (0, 0))
                    w = np.cross(v[f[:, 1]] - v[f[:, 0]], v[f[:, 2]] - v[f[:, 0]])
                    some = np.linalg.norm(w, axis=1) > 1e-9
                    w, n = (x / np.maximum(np.linalg.norm(x, axis=-1, keepdims=True), 1e-30) for x in (w, n))
                    self.corners.setdefault(name, []).append(np.concatenate([v[f], n[f], uv[f], np.repeat(w[:, None], 3, 1)], -1)[some].reshape(-1, 11))
        self.corners = {n: np.concatenate(x) for n, x in self.corners.items()} if clip is None else {}
        return {n: np.concatenate(x) for n, x in o.items()}

    @staticmethod
    def sampled(t, x, how, at, turn):
        x = x.reshape(len(t), 3 if how == "CUBICSPLINE" else 1, -1)
        i = int(np.clip(np.searchsorted(t, at + 1e-6, "right") - 1, 0, max(len(t) - 2, 0)))
        n, mid = min(i + 1, len(t) - 1), 1 if how == "CUBICSPLINE" else 0
        long = t[n] - t[i]
        k = np.clip((at - t[i]) / long, 0, 1) if long > 0 else 0.
        p, q = x[i, mid], x[n, mid]
        if how == "STEP":
            o = q if at + 1e-6 >= t[n] else p
        elif how == "CUBICSPLINE":
            o = (2 * k ** 3 - 3 * k ** 2 + 1) * p + (k ** 3 - 2 * k ** 2 + k) * long * x[i, 2] + (3 * k ** 2 - 2 * k ** 3) * q + (k ** 3 - k ** 2) * long * x[n, 0]
        elif turn:
            d = p @ q
            q, a = q * np.sign(d or 1), np.arccos(min(abs(d), 1))
            o = p if a < 1e-5 else (np.sin((1 - k) * a) * p + np.sin(k * a) * q) / np.sin(a)
        else:
            o = p + (q - p) * k
        return o


def apart(a, b):
    """How far two sets of triangles are from each other at the most, whatever order they and their corners are in."""
    if a.shape != b.shape:
        return np.inf

    def even(x):
        m = x.mean(1)
        w = m @ (1, 1.618, 2.718)
        return m[np.argsort(w)], np.sort(x @ (.3, .5, .9), 1)[np.argsort(w)]
    near = 0.
    for p, q in zip(even(a), even(b)):
        near = max(near, float(np.quantile(np.abs(p - q), .98)))
    return near


def corners_off(a, b, size, many=150):
    """Of some corners of a: how far the ways, the uv and the side seen of the nearest like it in b are from its own."""
    worst = np.zeros(3)
    for x in a[np.unique(np.linspace(0, len(a) - 1, many).astype(int))]:
        y = b[(np.abs(b[:, :3] - x[:3]) < 3e-5 * max(size, 1)).all(1)]
        if len(y):
            d = np.nan_to_num(np.abs(y - x)[:, 3:])
            d = np.stack([d[:, :3].max(1) * (np.linalg.norm(np.nan_to_num(x[3:6])) > .5), d[:, 3:5].max(1), d[:, 5:].max(1)], 1)
            worst = np.maximum(worst, d[(d * (1, 1, .2)).sum(1).argmin()])
    return worst


# ---- what is built here
class Build:
    def __init__(self):
        self.j, self.b = {"asset": {"version": "2.0", "generator": "back.py"}, "scene": 0, "scenes": [{"nodes": []}], "nodes": [], "meshes": [], "materials": [], "accessors": [], "bufferViews": []}, b""

    def view(self, b, **more):
        self.b += bytes(-len(self.b) % 4)
        self.j["bufferViews"].append({"buffer": 0, "byteOffset": len(self.b), "byteLength": len(b), **more})
        self.b += b
        return len(self.j["bufferViews"]) - 1

    def add(self, x, kind=5126, normal=False, sparse=False, inside=None, type_=None):
        """An accessor: sparse: only what is not 0 is there; inside (view, offset): in a view that others share."""
        x = np.asarray(x, float)
        x = x.reshape(len(x), -1)
        t = np.dtype(NUMS[kind])
        y = np.rint(x * np.iinfo(t).max).astype(t) if normal else x.astype(t)
        a = {"componentType": kind, "count": len(x), "type": type_ or {1: "SCALAR", 2: "VEC2", 3: "VEC3", 4: "VEC4", 16: "MAT4"}[x.shape[1]], **({"normalized": True} if normal else {})}
        if sparse:
            on = np.flatnonzero(np.abs(x).max(1) > 0)
            a["sparse"] = {"count": len(on), "indices": {"bufferView": self.view(on.astype("<u2").tobytes()), "componentType": 5123}, "values": {"bufferView": self.view(y[on].tobytes())}}
        elif inside:
            a.update(bufferView=inside[0], byteOffset=inside[1])
        else:
            wide = t.itemsize * x.shape[1]
            if wide % 4 and x.shape[1] > 1:                   # each begins at a whole four
                y = np.pad(y, ((0, 0), (0, (4 - wide % 4) // t.itemsize)))
                a["bufferView"] = self.view(y.tobytes(), byteStride=wide + 4 - wide % 4)
            else:
                a["bufferView"] = self.view(y.tobytes())
        self.j["accessors"].append(a)
        return len(self.j["accessors"]) - 1

    def picture(self, x, sampler=None, uri=False):
        x = np.asarray(x, np.uint8)
        kind, rows = {1: 0, 3: 2, 4: 6}[x.shape[2]], b"".join(b"\0" + r.tobytes() for r in x)
        part = lambda n, d: struct.pack(">I", len(d)) + n + d + struct.pack(">I", zlib.crc32(n + d))            # noqa: E731
        b = b"\x89PNG\r\n\x1a\n" + part(b"IHDR", struct.pack(">IIBBBBB", x.shape[1], x.shape[0], 8, kind, 0, 0, 0)) + part(b"IDAT", zlib.compress(rows)) + part(b"IEND", b"")
        import base64
        self.j.setdefault("images", []).append({"uri": "data:image/png;base64," + base64.b64encode(b).decode()} if uri else {"bufferView": self.view(b), "mimeType": "image/png"})
        t = {"source": len(self.j["images"]) - 1}
        if sampler:
            self.j.setdefault("samplers", []).append(sampler)
            t["sampler"] = len(self.j["samplers"]) - 1
        self.j.setdefault("textures", []).append(t)
        return {"index": len(self.j["textures"]) - 1}

    def node(self, root=True, **x):
        self.j["nodes"].append(x)
        if root:
            self.j["scenes"][0]["nodes"].append(len(self.j["nodes"]) - 1)
        return len(self.j["nodes"]) - 1

    def write(self, path):
        self.j["buffers"] = [{"byteLength": len(self.b)}]
        used = sorted(set(re.findall(r'"((?:KHR|EXT)_\w+)": ', json.dumps(self.j))))
        j = json.dumps({**self.j, **({"extensionsUsed": used} if used else {})}).encode()
        j += b" " * (-len(j) % 4)
        b = self.b + bytes(-len(self.b) % 4)
        with open(path, "wb") as f:
            f.write(struct.pack("<4sIII4s", b"glTF", 2, 28 + len(j) + len(b), len(j), b"JSON") + j + struct.pack("<I4s", len(b), b"BIN\0") + b)
        return path


def tube(n=8, rows=12, r=.1, high=1., at=(0, 0, 0)):
    """A tube along the file's own y: places, ways, uv inside 0 to 1, triangles."""
    u, h = np.meshgrid(np.linspace(0, 1, n + 1), np.linspace(0, 1, rows))
    way = np.stack([np.sin(u * 2 * np.pi), 0 * u, np.cos(u * 2 * np.pi)], -1).reshape(-1, 3)
    v = way * r + np.stack([0 * u, h * high, 0 * u], -1).reshape(-1, 3) + at
    i = (np.arange(rows - 1)[:, None] * (n + 1) + np.arange(n)).ravel()
    return v, way, np.c_[u.ravel(), h.ravel()] * .9 + .05, np.r_[np.c_[i, i + 1, i + n + 2], np.c_[i, i + n + 2, i + n + 1]]


def light(x): return np.where(np.asarray(x) <= .04045, np.asarray(x) / 12.92, ((np.asarray(x) + .055) / 1.055) ** 2.4)
def screen(x): return np.where(np.asarray(x) <= .0031308, np.asarray(x) * 12.92, 1.055 * np.maximum(x, 1e-9) ** (1 / 2.4) - .055)

pixels = {}


def unpacked(b):
    """A picture of a file, of a large one every so many-th dot."""
    k = hashlib.sha256(b).digest()
    if k not in pixels:
        x = np.asarray(ra._unpacked(b))
        pixels[k] = x[::max(1, x.shape[0] // 256), ::max(1, x.shape[1] // 256)].copy()
    return pixels[k]




SLOTS = {"baseColorTexture": 1, "metallicRoughnessTexture": 1, "normalTexture": 0, "occlusionTexture": 0, "emissiveTexture": 0}


def looks_of(f):
    """What each material of a file comes to where its pictures are asked, number and picture in one, and all else of it with the bytes of a picture in the place of its number."""
    out = {}
    for m in f.j.get("materials", ()):
        q, e = m.get("pbrMetallicRoughness", {}), m.get("extensions", {})

        def seen(t):
            i = f.j["textures"][t["index"]]
            i = f.j["images"][i.get("source", i.get("extensions", {}).get("EXT_texture_webp", {}).get("source"))]
            if "uri" in i:
                import base64
                return unpacked(base64.b64decode(i["uri"].split(",")[1]))
            return unpacked(f.view(i["bufferView"])[0])

        def whole(x):
            return {k: seen({"index": y}).tobytes() if k == "index" or k == "texture" else whole(y) for k, y in x.items()} if isinstance(x, dict) else [whole(y) for y in x] if isinstance(x, list) else x
        o, mode, factor = {}, m.get("alphaMode", "OPAQUE"), np.array([*q.get("baseColorFactor", (1, 1, 1, 1))], float)
        c = seen(q["baseColorTexture"]) / 255. if "baseColorTexture" in q else np.ones((1, 1, 4))
        o["color"], o["there"] = light(c[..., :3]) * factor[:3], (c[..., 3] if c.shape[2] == 4 else np.ones(c.shape[:2])) * factor[3] if mode != "OPAQUE" else np.ones((1, 1))
        x = seen(q["metallicRoughnessTexture"]) / 255. if "metallicRoughnessTexture" in q else np.ones((1, 1, 3))
        o["rough"], o["metal"] = x[..., 1] * q.get("roughnessFactor", 1), x[..., 2] * q.get("metallicFactor", 1)
        t = m.get("occlusionTexture")
        o["ao"] = 1 + t.get("strength", 1) * (seen(t)[..., 0] / 255. - 1) if t else np.ones((1, 1))
        t = m.get("emissiveTexture")
        o["glow"] = (light(seen(t)[..., :3] / 255.) if t else np.ones((1, 1, 3))) * m.get("emissiveFactor", (0, 0, 0)) * e.get("KHR_materials_emissive_strength", {}).get("emissiveStrength", 1)
        t = m.get("normalTexture")
        n = (seen(t)[..., :3] / 127.5 - 1) * (t.get("scale", 1), t.get("scale", 1), 1) if t else np.float64([[[0, 0, 1]]])
        o["normal"] = n / np.linalg.norm(n, axis=-1, keepdims=True)
        t = e.get("KHR_materials_transmission", {})
        o["glass"] = t.get("transmissionFactor", 0) * (seen(t["transmissionTexture"])[..., 0] / 255. if "transmissionTexture" in t else np.ones((1, 1)))
        for slot, in_ in SLOTS.items():
            t = (q if in_ else m).get(slot)
            s = f.j["textures"][t["index"]].get("sampler") if t else None
            o["wrap " + slot] = {k: v for k, v in (f.j["samplers"][s] if s is not None else {}).items() if (k.startswith("wrap") and v == 33648) or v in (9728, 9984, 9986)}
        o["rest"] = {"alphaMode": mode, "cut": m.get("alphaCutoff", .5) if mode == "MASK" else None, "two": m.get("doubleSided", False), "ext": {k: whole(x) for k, x in e.items() if k not in ("KHR_materials_transmission", "KHR_materials_emissive_strength")},
                     "extras": {k: whole(x) for k, x in (m.get("extras") or {}).items() if k != "relay"}, "own": {k: x for k, x in (m.get("extras") or {}).get("relay", {}).items() if k not in ("tint", "under", "sheer", "marks", "through")}}
        out[m.get("name", "Body")] = o
    return out


def alike(a, b, by=2e-3):
    if isinstance(a, dict) and isinstance(b, dict):
        return a.keys() == b.keys() and all(alike(a[k], b[k], by) for k in a)
    if isinstance(a, (list, tuple)) and isinstance(b, (list, tuple)):
        return len(a) == len(b) and all(alike(x, y, by) for x, y in zip(a, b))
    return abs(a - b) <= by * max(1, abs(a)) if all(isinstance(x, (int, float)) for x in (a, b)) else a == b


def over(a, b):
    """The two at one size."""
    h, w = max(a.shape[0], b.shape[0]), max(a.shape[1], b.shape[1])
    return (x if x.shape[:2] == (h, w) else np.repeat(np.repeat(x, h // x.shape[0], 0), w // x.shape[1], 1) for x in (a, b))


def differ(a, b, step=.0085):
    """What two files are not alike in, in words."""
    f, g, o = File(a), File(b), []
    p, q = f.at(), g.at()
    size = max(float(np.ptp(np.concatenate([x.reshape(-1, 3) for x in p.values()]), axis=0).max()), 1e-9)
    for n in sorted({*p, *q}):
        x = apart(p[n], q[n]) if n in p and n in q else np.inf
        if x > 2e-5 * max(size, 1):
            o.append(f"{n}: {x:.2g} m off" if np.isfinite(x) else f"{n}: {len(p.get(n, ()))} triangles, then {len(q.get(n, ()))}")
    f.at(), g.at()
    for n in f.corners:
        x = corners_off(f.corners[n], g.corners[n], size) if n in g.corners else (0, 0, 0)
        o += [f"{n}: {what} off by {y:.3g}" for what, y, most in zip(("normals", "uv", "the side seen"), x, (.02, 2e-4, .2)) if y > most]
    x, y = looks_of(f), looks_of(g)
    for n in p:
        for k in x.get(n, {}) if n in y else ():
            s, t = x[n][k], y[n][k]
            if isinstance(s, dict):
                for d in {*s, *t} if k == "rest" else ("",):
                    if not (alike(s[d], t[d]) if d else s == t):
                        o.append(f"{n}: {k} {d} {re.sub(r'b.{100,}', 'picture', str(s[d] if d else s))[:200]}, then {re.sub(r'b.{100,}', 'picture', str(t[d] if d else t))[:200]}")
                continue
            if s.shape[:2] != t.shape[:2] and max(s.shape[0], t.shape[0]) % min(s.shape[0], t.shape[0]):
                o.append(f"{n}: {k} is {s.shape}, then {t.shape}")
                continue
            s, t = over(s, t)
            off = np.abs(screen(s) - screen(t)).max() if k in ("color", "glow") and max(s.max(), t.max()) <= 1 else (np.abs(s - t) / max(1, s.max())).max()
            if off > step * (1.6 if k == "normal" else 1):
                o.append(f"{n}: {k} off by {off:.3g}")
    clips = [{c.get("name", f"clip{i}"): c for i, c in enumerate(z.j.get("animations", ()))} for z in (f, g)]
    if set(clips[0]) != set(clips[1]):
        o.append(f"clips {sorted(clips[0])}, then {sorted(clips[1])}")
    for n in sorted(set(clips[0]) & set(clips[1])):
        c, d = clips[0][n], clips[1][n]
        long = f.length(c), g.length(d)
        if abs(long[0] - long[1]) > 1e-4 * max(1, long[0]):
            o.append(f"clip {n}: {long[0]:.4f} s, then {long[1]:.4f} s")
        if (c.get("extras") or {}).get("loop") != (d.get("extras") or {}).get("loop"):
            o.append(f"clip {n}: loop")
        keys = np.unique(np.concatenate([f(s["input"])[:, 0] for s in c["samplers"]]))
        for t in keys[np.unique(np.linspace(0, len(keys) - 1, 9).astype(int))]:
            p, q = f.at(c, float(t)), g.at(d, float(t))
            off = max(apart(p[k], q[k]) for k in p if k in q)
            if off > 2e-4 * max(size, 1):
                o.append(f"clip {n}: {off * 1e3:.2g} mm off at {t:.3f} s")
                break
    for start in ("UCX_", "SOCKET_"):
        x, y = ([(i, z["name"]) for i, z in enumerate(h.j["nodes"]) if z.get("name", "").startswith(start)] for h in (f, g))
        if len(x) != len(y) or start == "SOCKET_" and {n for _, n in x} != {n for _, n in y}:
            o.append(f"{start}: {[n for _, n in x]}, then {[n for _, n in y]}")
    return o


def there_and_back(path, name=None):
    """Through read() and write(), twice: the file that comes, and what of it is not as it was."""
    m = ra.read(path)
    to = f"{'SM' if m.bones is None else 'SK'}_Back.glb"
    m.write(to)
    for p in (path, to):
        told(f"{name or os.path.basename(p)}: no field that nobody holds", not (x := unknown(File(p).j)), x)
    o = differ(path, to)
    if FILES:
        pixels.clear()
        return m, File(to), o
    ra.read(to).write(to[:-4] + "2.glb")
    return m, File(to), o + [f"the second time: {x}" for x in differ(to, to[:-4] + "2.glb")]


if FILES:
    for p in FILES:
        try:
            m, _, o = there_and_back(p, p)
            for x in o:
                print(f"{p}: {x}")
            said = m.told.get("wrong", []) + m.told.get("notes", [])
            print(f"{p}: {'same' if not o else f'{len(o)} differ'}{'; said: ' + ' | '.join(said) if said else ''}", flush=True)
        except Exception as e:
            print(f"{p}: FAILS {type(e).__name__} {str(e)[:300]}", flush=True)
    sys.exit()

rng = np.random.default_rng(3)
spots = lambda *each: np.stack([np.tile(np.repeat(np.repeat(np.array(x, np.uint8).reshape(2, 2), 8, 0), 8, 1), (1, 1)) for x in each], -1)              # noqa: E731
COLOR, ORM, N = spots((250, 200, 60, 128), (250, 120, 200, 30), (250, 90, 10, 180)), spots((255, 200, 90, 30), (250, 200, 128, 60), (255, 0, 255, 128)), spots((128, 200, 90, 128), (128, 90, 190, 140), (255, 210, 220, 253))
ALPHA = np.concatenate([COLOR, spots((255, 190, 90, 0))], -1)

# ---- every number of a material, with its picture and without
STUFFS = {
    "plain": lambda b: {"pbrMetallicRoughness": {"baseColorFactor": [.8, .1, .05, 1], "metallicFactor": 1., "roughnessFactor": .35}},
    "bare": lambda b: {},
    "half said": lambda b: {"pbrMetallicRoughness": {"roughnessFactor": .2}},
    "tinted": lambda b: {"pbrMetallicRoughness": {"baseColorTexture": b.picture(COLOR), "baseColorFactor": [1, .05, .3, 1], "metallicRoughnessTexture": b.picture(ORM), "metallicFactor": 0., "roughnessFactor": .3}},
    "half metal": lambda b: {"pbrMetallicRoughness": {"baseColorTexture": b.picture(COLOR), "metallicRoughnessTexture": b.picture(ORM), "metallicFactor": .5}},
    "only rough": lambda b: {"pbrMetallicRoughness": {"baseColorFactor": [.2, .3, .4, 1], "metallicRoughnessTexture": b.picture(ORM)}},
    "only colour": lambda b: {"pbrMetallicRoughness": {"baseColorTexture": b.picture(COLOR), "metallicFactor": 0., "roughnessFactor": .8}},
    "normal .4": lambda b: {"normalTexture": {**b.picture(N), "scale": .4}},
    "normal 2": lambda b: {"normalTexture": {**b.picture(N), "scale": 2.}, "pbrMetallicRoughness": {"metallicFactor": 0.}},
    "shade": lambda b: {"pbrMetallicRoughness": {"metallicRoughnessTexture": (x := b.picture(ORM))}, "occlusionTexture": {**x, "strength": .5}},
    "shade apart": lambda b: {"pbrMetallicRoughness": {"metallicRoughnessTexture": b.picture(ORM)}, "occlusionTexture": b.picture(np.repeat(np.repeat(ORM[:, ::-1], 2, 0), 2, 1))},
    "shade alone": lambda b: {"occlusionTexture": {**b.picture(ORM), "strength": .7}},
    "glow": lambda b: {"emissiveFactor": [1., .2, .02], "pbrMetallicRoughness": {"baseColorFactor": [.1, .1, .1, 1]}},
    "glow strong": lambda b: {"emissiveFactor": [.5, .2, .02], "extensions": {"KHR_materials_emissive_strength": {"emissiveStrength": 8.}}},
    "glow drawn": lambda b: {"emissiveTexture": b.picture(COLOR), "emissiveFactor": [.5, 1, 1], "pbrMetallicRoughness": {"baseColorFactor": [.1, .1, .1, 1]}},
    "glow drawn, off": lambda b: {"emissiveTexture": b.picture(COLOR)},
    "cut": lambda b: {"pbrMetallicRoughness": {"baseColorTexture": b.picture(ALPHA)}, "alphaMode": "MASK", "alphaCutoff": .3, "doubleSided": True},
    "cut, one side": lambda b: {"pbrMetallicRoughness": {"baseColorTexture": b.picture(ALPHA), "baseColorFactor": [1, 1, 1, .8]}, "alphaMode": "MASK"},
    "alpha that is nothing": lambda b: {"pbrMetallicRoughness": {"baseColorTexture": b.picture(ALPHA), "metallicFactor": 0.}},
    "veil": lambda b: {"pbrMetallicRoughness": {"baseColorFactor": [.9, .8, .8, .4], "metallicFactor": 0.}, "alphaMode": "BLEND"},
    "veil drawn": lambda b: {"pbrMetallicRoughness": {"baseColorTexture": b.picture(ALPHA), "baseColorFactor": [1, .5, 1, .5], "metallicFactor": 0.}, "alphaMode": "BLEND"},
    "veil over a picture": lambda b: {"pbrMetallicRoughness": {"baseColorTexture": b.picture(COLOR), "baseColorFactor": [1, 1, 1, .5], "metallicFactor": 0.}, "alphaMode": "BLEND"},
    "a leaf": lambda b: {"pbrMetallicRoughness": {"baseColorFactor": [.1, .5, .1, 1], "metallicFactor": 0.}},
    "inline": lambda b: {"pbrMetallicRoughness": {"baseColorTexture": b.picture(COLOR, uri=True), "metallicFactor": 0.}},
    "dots": lambda b: {"pbrMetallicRoughness": {"baseColorTexture": b.picture(COLOR, {"magFilter": 9728, "minFilter": 9728}), "metallicFactor": 0.}},
    "pane": lambda b: {"pbrMetallicRoughness": {"roughnessFactor": 0., "metallicFactor": 0.}, "extensions": {"KHR_materials_transmission": {"transmissionFactor": .9}}},
    "thick glass": lambda b: {"pbrMetallicRoughness": {"roughnessFactor": .1, "metallicFactor": 0.}, "extensions": {"KHR_materials_transmission": {"transmissionFactor": 1.}, "KHR_materials_ior": {"ior": 1.33}, "KHR_materials_volume": {"thicknessFactor": .2, "attenuationDistance": .5, "attenuationColor": [.2, .8, .6]}}},
    "glass, no haze": lambda b: {"pbrMetallicRoughness": {"roughnessFactor": .1, "metallicFactor": 0.}, "extensions": {"KHR_materials_transmission": {"transmissionFactor": 1.}, "KHR_materials_volume": {"thicknessFactor": .2}}},
    "glass drawn": lambda b: {"pbrMetallicRoughness": {"baseColorTexture": b.picture(COLOR), "metallicFactor": 0., "roughnessFactor": .1}, "extensions": {"KHR_materials_transmission": {"transmissionFactor": .5, "transmissionTexture": b.picture(ORM)}}},
    "lacquer": lambda b: {"pbrMetallicRoughness": {"baseColorFactor": [.5, 0, 0, 1], "metallicFactor": 0.}, "extensions": {"KHR_materials_clearcoat": {"clearcoatFactor": .7, "clearcoatRoughnessFactor": .2, "clearcoatTexture": b.picture(ORM), "clearcoatNormalTexture": {**b.picture(N), "scale": .5}}}},
    "lacquer, smooth": lambda b: {"extensions": {"KHR_materials_clearcoat": {"clearcoatFactor": 1.}}},
    "velvet": lambda b: {"pbrMetallicRoughness": {"baseColorTexture": b.picture(COLOR), "metallicFactor": 0.}, "extensions": {"KHR_materials_sheen": {"sheenColorFactor": [.4, .1, .1], "sheenRoughnessFactor": .7}}},
    "brushed": lambda b: {"pbrMetallicRoughness": {"roughnessFactor": .3}, "extensions": {"KHR_materials_anisotropy": {"anisotropyStrength": .6, "anisotropyRotation": .5, "anisotropyTexture": b.picture(N)}}},
    "dull": lambda b: {"pbrMetallicRoughness": {"metallicFactor": 0.}, "extensions": {"KHR_materials_specular": {"specularFactor": .2, "specularColorFactor": [1, .5, .5]}}},
    "soap": lambda b: {"extensions": {"KHR_materials_iridescence": {"iridescenceFactor": 1., "iridescenceIor": 1.3}, "KHR_materials_dispersion": {"dispersion": .2}}},
    "flat": lambda b: {"pbrMetallicRoughness": {"baseColorFactor": [1, 1, 0, 1]}, "extensions": {"KHR_materials_unlit": {}}},
    "petal": lambda b: {"pbrMetallicRoughness": {"baseColorFactor": [.9, .4, .5, 1], "metallicFactor": 0.}, "doubleSided": True, "extensions": {"KHR_materials_diffuse_transmission": {"diffuseTransmissionFactor": .6, "diffuseTransmissionColorFactor": [1, .2, .2]}}},
    "ours": lambda b: {"pbrMetallicRoughness": {"baseColorFactor": [.9, .6, .5, 1], "metallicFactor": 0.}, "extras": {"relay": {"soft": .003, "under": [.9, .6, .5], "live": {"how": "flicker", "every": .2}}, "mine": {"id": 7}}},
}
b = Build()
for i, (name, of) in enumerate(STUFFS.items()):
    v, n, uv, f = tube(at=(i * .5, 0, 0))
    b.j["materials"].append({"name": name, **of(b)})
    b.j["meshes"].append({"name": name, "primitives": [{"attributes": {"POSITION": b.add(v), "NORMAL": b.add(n), "TEXCOORD_0": b.add(uv)}, "indices": b.add(f.ravel(), 5123), "material": i}]})
    b.node(name=name, mesh=i)
m, g, o = there_and_back(b.write("SM_Stuffs.glb"), "materials")
for name in STUFFS:
    told(f"a material there and back: {name}", not (x := [y for y in o if f"{name}: " in y and y.split(": ")[-2 if "second" in y else 0].endswith(name)]), x)
told("materials: nothing else of them differs", not o, o)
L = m.looks
for name, k, x in (("tinted", "metal", 0), ("only colour", "rough", .8), ("plain", "rough", .35), ("glow strong", "power", 8.), ("cut", "cut", .3), ("lacquer, smooth", "coat_rough", 0), ("veil", "sheer", .6)):
    told(f"{name} says {k}", np.ndim(L[name].get(k)) == 0 and L[name].get(k) is not None and abs(L[name][k] - x) < 1e-3, L[name].get(k))
told("the tint is in the picture", abs(int(L["tinted"]["color"][0, 0, 1]) - round(255 * float(screen(light(250 / 255) * .05)))) <= 1, L["tinted"]["color"][0, 0])
told("a plain glow has its colour", np.allclose(L["glow"].get("glow", 0), screen([1., .2, .02]), atol=1e-3), L["glow"].get("glow"))
said = " ".join(m.told.get("notes", []))
told("what no look says is said, once", all(x in said for x in ("clearcoatTexture of lacquer",)) and len(m.told["notes"]) == 1 and not m.told.get("wrong"), m.told)
# What the maker changes is theirs.
m.looks["lacquer"] = {**L["lacquer"], "coat": .2, "color": (0., 0., 1.)}
m.looks["pane"] = {"color": "#808080", "rough": .5}
m.write("SM_New.glb")
new = {x["name"]: x for x in File("SM_New.glb").j["materials"]}
coat = new["lacquer"]["extensions"]["KHR_materials_clearcoat"]
told("what is changed stays changed", abs(coat["clearcoatFactor"] - .2) < 1e-6 and "clearcoatTexture" in coat and np.allclose(new["lacquer"]["pbrMetallicRoughness"]["baseColorFactor"][:3], (0, 0, 1)) and "extensions" not in new["pane"], (coat, new["pane"]))

# ---- arrays of every kind: interleaved, sparse, 8, 16 and 32 bits, no indices, uv of another number, turned uv, colours by point, hulls, sockets, parents that turn, scale and mirror
b = Build()
v, n, uv, f = tube()
b.j["materials"] = [{"name": "Oak board"}, {"name": "Oak board", "pbrMetallicRoughness": {"baseColorTexture": {**b.picture(COLOR), "texCoord": 1}, "metallicFactor": 0.}},
                    {"name": "Turned", "pbrMetallicRoughness": {"baseColorTexture": {**b.picture(COLOR, {"wrapS": 33648, "wrapT": 33071}), "extensions": {"KHR_texture_transform": {"offset": [.25, .5], "rotation": .5, "scale": [2, 3]}}}, "metallicFactor": 0.}},
                    {"name": "Dyed", "pbrMetallicRoughness": {"baseColorFactor": [1, 1, 1, 1], "metallicFactor": 0.}}, {"name": "No ways"}]
both = b.view(np.c_[v, n, uv].astype("<f4").tobytes(), byteStride=32)
one = {"POSITION": b.add(v, inside=(both, 0)), "NORMAL": b.add(n, inside=(both, 12)), "TEXCOORD_0": b.add(uv, inside=(both, 24))}
far = np.where(v > .8, v, 0)
hue = np.clip(np.c_[v[:, 1], 1 - v[:, 1], .5 + 0 * v[:, 1]], 0, 1)
lame = n.copy()
lame[::7] = np.nan, 0, 0
b.j["meshes"] = [
    {"name": "one", "primitives": [{"attributes": one, "indices": b.add(f.ravel(), 5125), "material": 0}]},
    {"name": "two", "primitives": [{"attributes": {"POSITION": b.add(v), "NORMAL": b.add(n, 5120, True), "TEXCOORD_0": b.add(uv * 0 + .5), "TEXCOORD_1": b.add(uv, 5123, True)}, "indices": b.add(f.ravel(), 5121), "material": 1, "mode": 4}]},
    {"name": "three", "primitives": [{"attributes": {"POSITION": b.add(v[f].reshape(-1, 3)), "NORMAL": b.add(n[f].reshape(-1, 3), 5122, True), "TEXCOORD_0": b.add(uv[f].reshape(-1, 2), 5121, True)}, "material": 2}]},
    {"name": "sparse", "primitives": [{"attributes": {"POSITION": b.add(far, sparse=True), "NORMAL": b.add(n), "TEXCOORD_0": b.add(uv)}, "indices": b.add(f.ravel(), 5123), "material": 0}]},
    *({"name": f"dyed {k}", "primitives": [{"attributes": {"POSITION": b.add(v), "NORMAL": b.add(n), "TEXCOORD_0": b.add(uv), "COLOR_0": b.add(hue if k != 4 else np.c_[hue, np.ones(len(v))], *how)}, "indices": b.add(f.ravel(), 5123), "material": 3}]} for k, how in ((8, (5121, True)), (16, (5123, True)), (4, (5126,)))),
    {"name": "hull", "primitives": [{"attributes": {"POSITION": b.add(np.float64([(x, y, z) for x in (-.1, .1) for y in (0, 1) for z in (-.1, .1)]))}, "indices": b.add([0, 1, 3, 0, 3, 2, 4, 6, 7, 4, 7, 5, 0, 4, 5, 0, 5, 1, 2, 3, 7, 2, 7, 6, 0, 2, 6, 0, 6, 4, 1, 5, 7, 1, 7, 3], 5121)}]}]
half = float(np.sqrt(.5))
kid = b.node(False, name="two it is", mesh=1, translation=[1, 0, 0], rotation=[half, 0, 0, half])
over_ = b.node(name="a parent", children=[kid], translation=[0, 2, 0], rotation=[0, half, 0, half], scale=[2, 2, 2])
b.node(name="one", mesh=0)
b.node(name="three", mesh=2, scale=[-1, 1, 1], translation=[3, 0, 0])
b.node(name="sparse", mesh=3, matrix=[1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -2, 0, 0, 1])
for i in range(3):
    b.node(name=f"dyed {i}", mesh=4 + i, translation=[4 + i, 0, 0])
b.j["meshes"] += [{"name": "no ways", "primitives": [{"attributes": {"POSITION": b.add(v)}, "indices": b.add(f.ravel(), 5123), "material": 4}]}, {"name": "lame", "primitives": [{"attributes": {"POSITION": b.add(v), "NORMAL": b.add(lame)}, "indices": b.add(f.ravel(), 5123), "material": 4}]}]
for i in (8, 9):
    b.node(name=b.j["meshes"][i]["name"], mesh=i, translation=[i, 0, 0])
b.node(name="UCX_Thing_00", mesh=7)
b.node(name="UCX_Thing_01", mesh=7, translation=[3, 0, 0], scale=[-1, 1, 1])
b.node(name="SOCKET_grip", translation=[.1, .2, .3])
b.node(name="SOCKET_far end", translation=[.5, 1, 0], rotation=[.1, .2, .3, float(np.sqrt(1 - .14))])
m, g, o = there_and_back(b.write("SM_Arrays.glb"), "arrays")
o = [x for x in o if "Oak board" not in x]
told("arrays of every kind", not o, o)
far_ = m.n[m.v[m.f].mean(1)[:, 0] > 7]
told("what has no ways is flat there, and no way is no number", np.abs(np.linalg.norm(far_, axis=2) - 1).max() < 1e-4 and np.ptp(far_[m.v[m.f].mean(1)[m.v[m.f].mean(1)[:, 0] > 7][:, 0] < 8.5], axis=1).max() < 1e-6)
told("two materials of one name are two", m.mats[:2] == ["Oak board", "Oak board_2"] and abs(float(np.ptp(m.uv[m.mat == 1], axis=(0, 1)).min()) - .9) < .01, (m.mats, np.ptp(m.uv[m.mat == 1], axis=(0, 1))))
t = m.uv[m.mat == 2].reshape(-1, 2) * (1, -1) + (0, 1)
want = np.round(uv[f].reshape(-1, 2) * 255) / 255 * (2, 3)
want = np.c_[want[:, 0] * np.cos(.5) + want[:, 1] * np.sin(.5) + .25, want[:, 1] * np.cos(.5) - want[:, 0] * np.sin(.5) + .5]
told("uv that the file turns are turned", np.abs(np.sort(t, 0) - np.sort(want, 0)).max() < 1e-4, np.abs(np.sort(t, 0) - np.sort(want, 0)).max())
x = File("SM_Arrays.glb"), g
c = [np.sort(np.concatenate([np.c_[z(p["attributes"]["POSITION"])[:, 1], z(p["attributes"]["COLOR_0"])[:, :3]][z(p["indices"]).astype(int)[:, 0]] for s in z.j["meshes"] for p in s["primitives"] if "COLOR_0" in p["attributes"] and z.j["materials"][p["material"]]["name"] == "Dyed"]), 0) for z in x if any("COLOR_0" in p["attributes"] for s in z.j["meshes"] for p in s["primitives"])]
told("colours by point, of 8 and 16 bits and floats", len(c) == 2 and c[0].shape == c[1].shape and np.abs(c[0] - c[1]).max() < .012, [z.shape for z in c])
told("hulls are there, closed and outward", len(m.hulls) == 2 and all(np.einsum("ij,ij->i", h.v[h.f[:, 0]], np.cross(h.v[h.f[:, 1]], h.v[h.f[:, 2]])).sum() > 0 for h in m.hulls) and np.allclose(m.hulls[0].v.max(0), (.1, .1, 1)), m.hulls)
told("sockets are there", m.sockets.get("grip") == (.1, -.3, .2) and np.ndim(m.sockets.get("far end", (0,))[0]) == 1, m.sockets)


def turned(z, n):
    q = np.array(next(y for y in z.j["nodes"] if y["name"] == "SOCKET_" + n).get("rotation", (0, 0, 0, 1)))
    return q * np.sign(q[3])


told("a socket is turned as it was", np.abs(turned(x[0], "far end") - turned(g, "far end")).max() < 1e-4 and np.abs(turned(g, "grip") - (0, 0, 0, 1)).max() < 1e-6, turned(g, "far end"))
# They go where the mesh goes.
s = m.move((1, 0, 0), scale=2)
told("hulls and sockets go along", np.allclose(s.hulls[0].v.max(0), (1.2, .2, 2)) and np.allclose(s.sockets["grip"], (1.2, -.6, .4)) and len((s + m).hulls) == 4, (s.sockets, s.hulls))
s.write("SM_Two.glb")
told("and into the file", len([y for y in File("SM_Two.glb").j["nodes"] if y["name"].startswith("UCX_")]) == 2)
m[m.mat == 0].write("SM_Piece.glb")
told("a piece has not the hulls of the whole, and that is said", not [y for y in File("SM_Piece.glb").j["nodes"] if y["name"].startswith("UCX_")])
m.write("SM_None.glb", collide=(), sockets={})
told("collide=() is none", not [y for y in File("SM_None.glb").j["nodes"] if y["name"].startswith(("UCX_", "SOCKET_"))])

# ---- bones: under a parent in centimetres, two skins, five to a point, one part that hangs on a bone without a skin, shapes, clips of every kind
b = Build()
b.j["materials"] = [{"name": "Skin", "pbrMetallicRoughness": {"baseColorFactor": [1, .8, .7, 1], "metallicFactor": 0.}}, {"name": "Coat", "pbrMetallicRoughness": {"baseColorFactor": [.2, .2, .7, 1], "metallicFactor": 0.}}, {"name": "Knife", "pbrMetallicRoughness": {"roughnessFactor": .2}}]
v, n, uv, f = tube(rows=25)
v2, n2, _, f2 = tube(r=.13, rows=25, high=.6, at=(0, .2, 0))
# y up in the file; the armature is in centimetres and lies on its back, as some write it
hips = b.node(False, name="hips", translation=[0, 0, 10], rotation=[0, 0, 0, 1])
chest = b.node(False, name="the chest", translation=[0, 0, 30], rotation=[0, .1, 0, float(np.sqrt(.99))])
head = b.node(False, name="head", translation=[0, 0, 40])
knife = b.node(False, name="knife", mesh=2, scale=[100, 100, 100], translation=[20, 0, 0])
b.j["nodes"][hips]["children"], b.j["nodes"][chest]["children"] = [chest], [head, knife]
arm = b.node(name="Armature", children=[hips], rotation=[-half, 0, 0, half], scale=[.01, .01, .01])


def world_of(i):
    b.write("tmp.glb") if not b.j["meshes"] else None
    o, up = np.eye(4), {k: i for i, x in enumerate(b.j["nodes"]) for k in x.get("children", ())}
    while i is not None:
        x, m = b.j["nodes"][i], np.eye(4)
        a, c, d, e = x.get("rotation", (0, 0, 0, 1))
        m[:3, :3] = np.array([[1 - 2 * (c * c + d * d), 2 * (a * c - d * e), 2 * (a * d + c * e)], [2 * (a * c + d * e), 1 - 2 * (a * a + d * d), 2 * (c * d - a * e)], [2 * (a * d - c * e), 2 * (c * d + a * e), 1 - 2 * (a * a + c * c)]]) * x.get("scale", (1, 1, 1))
        m[:3, 3] = x.get("translation", (0, 0, 0))
        o, i = m @ o, up.get(i)
    return o


back = lambda joints: b.add(np.stack([np.linalg.inv(world_of(k)).T.reshape(-1) for k in joints]))         # noqa: E731
b.j["skins"] = [{"joints": [hips, chest, head], "inverseBindMatrices": back([hips, chest, head]), "skeleton": hips}, {"joints": [chest, hips], "inverseBindMatrices": back([chest, hips])}]
w = np.stack([np.clip(1 - v[:, 1] * 2, 0, 1), 0 * v[:, 1], np.clip(v[:, 1] * 2 - 1, 0, 1)], 1)
w[:, 1] = 1 - w.sum(1)
j8 = np.tile([0, 1, 2, 0], (len(v), 1))
w8 = np.c_[w * (.9, .9, .9), .1 * np.ones(len(v))]
goes_1, goes_2 = np.where((v[:, 1] > .9)[:, None], (0, .05, 0), (0, 0, 0)), n * .03 * np.clip(1 - np.abs(v[:, 1] - .5) * 4, 0, 1)[:, None]
k2 = np.clip(v2[:, 1] * 2 - .6, 0, 1)
b.j["meshes"] = [
    {"name": "body", "extras": {"targetNames": ["nod up", "breath"]}, "primitives": [{"attributes": {"POSITION": b.add(v), "NORMAL": b.add(n), "TEXCOORD_0": b.add(uv), "JOINTS_0": b.add(j8, 5121), "WEIGHTS_0": b.add(w8), "JOINTS_1": b.add(np.tile([1, 0, 0, 0], (len(v), 1)), 5121), "WEIGHTS_1": b.add(np.tile([.05, 0, 0, 0], (len(v), 1)))},
                                                                                         "indices": b.add(f.ravel(), 5123), "material": 0, "targets": [{"POSITION": b.add(goes_1, sparse=True)}, {"POSITION": b.add(goes_2), "NORMAL": b.add(0 * n)}]}]},
    {"name": "coat", "primitives": [{"attributes": {"POSITION": b.add(v2), "NORMAL": b.add(n2), "TEXCOORD_0": b.add(v2[:, :2]), "JOINTS_0": b.add(np.tile([0, 1, 0, 0], (len(v2), 1)), 5123), "WEIGHTS_0": b.add(np.c_[k2, 1 - k2, 0 * k2, 0 * k2], 5121, True)}, "indices": b.add(f2.ravel(), 5125), "material": 1}]},
    {"name": "knife", "primitives": [{"attributes": {"POSITION": b.add(v * .2), "NORMAL": b.add(n), "TEXCOORD_0": b.add(uv)}, "indices": b.add(f.ravel(), 5123), "material": 2}]}]
body = b.node(name="body", mesh=0, skin=0)
b.node(name="coat", mesh=1, skin=1)


def q_(axis, a):
    a = np.atleast_1d(a) / 2
    return np.c_[np.outer(np.sin(a), axis), np.cos(a)]


def clip(name, channels, **extras):
    a = {"name": name, "samplers": [], "channels": [], **({"extras": extras} if extras else {})}
    for node, path, t, x, how in channels:
        a["samplers"].append({"input": b.add(np.float64(t)), "output": b.add(np.asarray(x, float).reshape(-1, 1) if path == "weights" else x), **({"interpolation": how} if how else {})})
        a["channels"].append({"sampler": len(a["samplers"]) - 1, "target": {"node": node, "path": path}})
    b.j.setdefault("animations", []).append(a)


t20, t24, t2997 = np.arange(10) / 20, np.arange(9) / 24, np.arange(40) * 1001 / 30000
wave = lambda t: q_((1, 0, 0), .8 * np.sin(t * 9))          # noqa: E731
clip("ten at 20", [(chest, "rotation", t20, wave(t20), None)])
clip("nine at 24", [(head, "rotation", t24, wave(t24), "LINEAR"), (hips, "translation", t24, np.c_[40 * t24, 0 * t24, 10 + 20 * t24], None)], loop=True)
clip("forty at 29.97", [(chest, "rotation", t2997, wave(t2997), None)])
clip("few keys", [(chest, "rotation", [0, .5, 2], q_((0, 1, 0), [0, 1.5, .2]), None), (head, "rotation", [.25, 1.75], q_((0, 0, 1), [.4, -1]), None)])
clip("odd keys", [(chest, "rotation", [0, .1, .5437, 1.31], q_((1, 0, 0), [0, .3, -.3, .1]), None)])
clip("a pose", [(chest, "rotation", [0], q_((1, 0, 0), [.7]), None), (head, "translation", [0], [[0, 5, 40]], None), (body, "weights", [0], [1, .5], None)])
clip("stepped", [(head, "rotation", [0, .5, 1], q_((1, 0, 0), [0, .9, -.5]), "STEP")])
p3 = np.float64([[0, 0, 0], [0, 0, 10], [0, 0, 50], [40, 0, 0], [0, 10, 20], [0, 0, -30], [0, 0, 20], [0, 0, 10], [0, 0, 0]])
clip("bent", [(hips, "translation", [0, .5, 1], p3, "CUBICSPLINE"), (chest, "rotation", [0, 1], np.r_[q_((1, 0, 0), 0) * 0, q_((1, 0, 0), 0), [[.5, 0, 0, 0]], [[0, .5, 0, 0]], q_((1, 0, 0), 1.), q_((1, 0, 0), 0) * 0], "CUBICSPLINE")])
clip("breathes", [(body, "weights", [0, .5, 1], [0, 0, 1, .3, 0, 1], None)])
clip("walks off", [(arm, "translation", [0, 1], [[0, 0, 0], [0, 0, 1]], None), (hips, "translation", [0, 1], [[0, 0, 10], [0, 0, 20]], None)], fps=30)
m, g, o = there_and_back(b.write("SK_Bones.glb"), "bones")
told("bones, skins, shapes and clips there and back", not [x for x in o if "odd keys" not in x], o)
told("keys at odd times keep the clip's length", not [x for x in o if "odd keys" in x and " s, then" in x], o)
told("two skins are one skeleton", m.bones is not None and {"hips", "the chest", "head"} <= set(m.bones.names), m.bones and m.bones.names)
for name, many, fps in (("ten at 20", 10, 20), ("nine at 24", 9, 24), ("forty at 29.97", 40, 30000 / 1001), ("a pose", 1, 30)):
    told(f"clip {name}: as many frames, as fast", name in m.clips and len(m.clips[name]["turn"]) == many and abs(m.clips[name]["fps"] - fps) < .002, name in m.clips and (len(m.clips[name]["turn"]), m.clips[name]["fps"]))
told("loop is kept", m.clips["nine at 24"].get("loop") is True and "loop" not in m.clips["ten at 20"])
src = File("SK_Bones.glb")
for name, t in (("breathes", .5), ("breathes", .2), ("a pose", 0), ("ten at 20", .45), ("nine at 24", .1)):
    want = np.concatenate([*src.at(next(c for c in src.j["animations"] if c["name"] == name), t).values()])
    is_ = m.posed(name, t) if name in m.clips else m
    told(f"posed({name!r}, {t}) is the file at that time", (x := apart(want[..., [0, 2, 1]] * (1, -1, 1), is_.v[is_.f].astype(float))) < 1e-3, x)

# ---- what a mesh has no place for is said, all in one line
v, n, uv, f = tube()
b = Build()
b.j["cameras"] = [{"type": "perspective", "perspective": {"yfov": .6, "znear": .1}}]
b.j["materials"] = [{"name": "A"}]
b.j["extensions"] = {"KHR_lights_punctual": {"lights": [{"type": "point"}]}}
a = {"POSITION": b.add(v), "NORMAL": b.add(n), "TEXCOORD_0": b.add(uv), "TEXCOORD_1": b.add(uv), "TEXCOORD_2": b.add(uv * .5), "COLOR_1": b.add(np.abs(n)), "_HEAT": b.add(v[:, 0])}
b.j["meshes"] = [{"name": "a", "weights": [.5], "primitives": [{"attributes": a, "indices": b.add(f.ravel(), 5123), "material": 0, "targets": [{"POSITION": b.add(n * .1)}]}]}]
b.node(name="a", mesh=0, extras={"price": 3})
b.node(name="eye", camera=0)
b.node(name="lamp", extensions={"KHR_lights_punctual": {"light": 0}})
b.write("SM_Said.glb")
m = ra.read("SM_Said.glb")
said = " ".join(m.told.get("wrong", ()))
told("what is left out is said, in one line", len(m.told.get("wrong", ())) == 1 and all(x in said for x in ("cameras", "lights", "TEXCOORD_2", "COLOR_1", "_HEAT", "at rest")) and "TEXCOORD_1" not in said, said)
told("no field that nobody holds: what is said", not (x := unknown(File("SM_Said.glb").j)), x)
told("and a new field makes this fail", unknown({"materials": [{"name": "x", "newTexture": {"index": 0}}], "nodes": [{"tilt": 1}]}) == ["materials/newTexture/index", "nodes/tilt"])

# ---- what our own write() puts in a file, by every word a look has
m = ra.Mesh(*(lambda v, n, uv, f: (v[:, [0, 2, 1]] * (1, -1, 1), f))(*tube(24, 30)), mat="Body")
m = m.unwrap(256)
o = []
pic = np.repeat(np.repeat(COLOR, 16, 0), 16, 1)
for name, look in {"pane": {"glass": 1, "depth": 0}, "bottle": {"glass": 1, "depth": .1, "color": "#80c0a0"}, "sooty": {"glass": pic[..., 1], "rough": pic[..., 0], "depth": 0}, "wax": {"color": "#e0c0a0", "soft": .004}, "silk": {"color": pic, "sheen": .5}, "car": {"color": "#a01010", "coat": .8, "coat_rough": .1},
                   "ember": {"color": "#101010", "glow": (255, 120, 0), "power": 8}, "drawn ember": {"color": "#101010", "glow": pic, "power": 3.}, "gauze": {"color": "#f0f0f0", "sheer": .6}, "petal": {"color": "#e07090", "through": .5, "two_sided": True}, "water": {"color": "#a0c0c0", "glass": .8, "ior": 1.33},
                   "lace": {"color": np.concatenate([pic, pic[..., :1]], -1), "cut": .4}, "iron": {"color": pic, "metal": 1, "rough": .35, "normal": np.repeat(np.repeat(N, 16, 0), 16, 1), "ao": pic[..., 2]}}.items():
    x = m.copy(mats=[name], looks={name: look})
    x.write("SM_Word.glb")
    back, _, l = there_and_back("SM_Word.glb", name)
    told(f"a look of ours there and back: {name}", not l and not back.told, (l, back.told))
glowing = ra.read("SM_Word.glb")
for kind in ("grass", "moss", "fur"):
    x = m.strands(kind, **({"length": .03} if kind == "fur" else {}), tris=2000)
    x.write("SM_Hair.glb")
    back, _, l = there_and_back("SM_Hair.glb", kind)
    told(f"{kind} there and back", not l and not back.told, (l, back.told))
    told(f"{kind} is no metal", all(np.max(y.get("metal", 0)) == 0 for y in back.looks.values()), [np.mean(y.get("metal", 0)) for y in back.looks.values()])
# ---- what is given wrongly is answered in words: a picture, a pose, a shape, a clip, how far its far ones are; and what is right is not
def words(f, *args, **k):
    try:
        f(*args, **k)
    except ra.Wrong as e:
        return str(e)
    except Exception as e:
        return f"NO WORDS: {type(e).__name__} {e}"
    return ""


def wrong(what, has, f, *args, **k):
    x = words(f, *args, **k)
    told(f"in words: {what}", x and "NO WORDS" not in x and has in x, x or "nothing")


def says(what, has, f):
    """One line of what write() tells, and none of it where has is None."""
    m, *more = f if isinstance(f, tuple) else (f,)
    m.told = {}
    m.write("SK_Odd.glb" if m.bones is not None else "SM_Odd.glb", **(more[0] if more else {}))
    l = [str(x) for x in (*m.told.get("wrong", ()), *m.told.get("notes", ()))]
    told(f"told: {what}" if has else f"nothing told: {what}", any(has in x for x in l) if has else not l, l)


m = ra.Mesh(*(lambda v, n, uv, f: (v[:, [0, 2, 1]] * (1, -1, 1), f))(*tube(24, 30)), mat="Body").unwrap(128)
m.looks = {"Body": {"color": np.full((128, 128, 3), 180, np.uint8), "rough": .6}}
wrong("a picture of (3, h, w)", "(3, 64, 64)", m.write, "x.glb", {"Body": {"color": np.zeros((3, 64, 64), np.uint8)}})
wrong("a picture of nothing", "", m.write, "x.glb", {"Body": {"color": np.zeros((0, 64, 3), np.uint8)}})
wrong("no file", "nowhere.glb", ra.read, "nowhere.glb")
wrong("collide=True", "convex", m.write, "x.glb", collide=True)
wrong("far=[2.]", "2", m.write, "x.glb", far=[2.])
wrong("bake of things in a list", "", m.bake, [m])
told("the mean of a picture is a number", isinstance(round(m.looks["Body"]["color"].view(ra._Picture).mean()), int) if hasattr(ra, "_Picture") else False)
x = m.copy()
x.looks = {"Body": {"color": (np.random.default_rng(1).random((128, 128, 3)) * 1.4).astype(np.uint8), "rough": .6}}
says("a colour of 0 to 1 in whole numbers", "uint8", x)
says("far ones in the wrong order", "far", (m, {"far": [.1, .5]}))
says("a plain thing", None, m)
says("far ones in order", None, (m, {"far": [.5, .2]}))
b_ = ra.Bones(["root", "low", "high"], [-1, 0, 1], [(0, 0, 0), (0, 0, .2), (0, 0, .6)])
k = m.copy()
up = np.clip((k.v[:, 2] - .3) / .4, 0, 1)
k.bones, k.joints, k.weights = b_, np.tile([1, 2, 0, 0], (len(k.v), 1)), np.stack([1 - up, up, 0 * up, 0 * up], 1).astype(np.float32)
turns = np.zeros((9, 3, 3), np.float32)
turns[:, 2, 0] = 40 * np.sin(np.arange(9) / 8 * np.pi)
q = k.copy(clips={"Nod": {"turn": turns, "fps": 24, "loop": True}})
says("a clip that is right, and goes round", None, q)
says("one of 1.5 degrees", None, k.copy(clips={"Breath": {"turn": turns / 40 * 1.5, "fps": 24}}))
says("turns in radians", "radians", k.copy(clips={"Nod": {"turn": np.radians(turns / 40 * 90), "fps": 24}}))
quat = np.zeros((9, 3, 4), np.float32)
quat[..., 0] = 1
says("turns that begin with w", "w", k.copy(clips={"Nod": {"turn": quat, "fps": 24}}))
says("turns that end with it", None, k.copy(clips={"Nod": {"turn": quat[..., [1, 2, 3, 0]], "fps": 24}}))
jump = turns.copy()
jump[:, 2, 0] = np.linspace(0, 80, 9)
says("a loop that jumps", "loop", k.copy(clips={"Nod": {"turn": jump, "fps": 24, "loop": True}}))
says("the same that is no loop", None, k.copy(clips={"Nod": {"turn": jump, "fps": 24}}))
ways_ = np.where(k.v[:, 2:] > .8, .03, 0) * np.float32([[1, 0, 0]])
says("a shape of ways", None, k.copy(shapes={"out": ways_}))
says("a shape given as places", "places", k.copy(shapes={"out": k.v + ways_}))
for what, pose in (("a turn that is no number", {"high": (np.nan, 0, 0)}), ("two numbers of a turn", {"high": (1, 2)}), ("a pose that is a number", 3)):
    wrong(what, "", q.posed, pose)
told("four numbers of a turn: in words, or x y z w", "NO WORDS" not in words(q.posed, {"high": (1, 2, 3, 4)}))
k.shapes = {"out": ways_}
k.clips = {"Out": {"turn": turns, "fps": 8, "shapes": {"out": np.linspace(0, 1, 9)}}}
told("posed() has the shapes of the clip", np.abs(k.posed("Out", 1.).v - k.copy(shapes={}, clips={"Out": {"turn": turns, "fps": 8}}).posed("Out", 1.).v).max() > .02)
x = k.copy(shapes={}, clips={})
(x + x.strands("fur", length=.03, tris=2000)).write("SK_Hair.glb", far=[.4])
for p in ("SK_Hair.glb", "SK_Hair_LOD1.glb"):
    back, _, l = there_and_back(p)
    told(f"fur with bones there and back, {p}", not l and not any("leaves out" in x for x in back.told.get("wrong", ())), (l, back.told))
# A sheet made coarser: what the slow sums of before came to, of a sheet whose points lie nowhere even.
n_, r_ = 60, np.random.default_rng(0)
x, y = np.meshgrid(np.linspace(0, 1, n_), np.linspace(0, 1.4, n_))
v = np.c_[x.ravel(), y.ravel(), .05 * np.sin(9 * x.ravel())] + r_.normal(size=(n_ * n_, 3)) * .1 / n_
i = (np.arange(n_ - 1)[:, None] * n_ + np.arange(n_ - 1)).ravel()
f = np.r_[np.c_[i, i + 1, i + n_ + 1], np.c_[i, i + n_ + 1, i + n_]]
f = f[~((np.abs(v[f].mean(1)[:, 0] - .5) < .02) & (v[f].mean(1)[:, 1] < .7))]
a, b = ra._coarser(v, f, .05)
told("a sheet made coarser is the same as before", (len(a), len(b), zlib.crc32(np.int64(a).tobytes()), zlib.crc32(np.int64(b).tobytes())) == (597, 1051, 2937587495, 4036504149))
print("all well" if not bad else f"{len(bad)} BAD")
sys.exit(bool(bad))
